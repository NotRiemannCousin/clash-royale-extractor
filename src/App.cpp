#include <CrExtractor/App.hpp>

#include <algorithm>
#include <chrono>
#include <deque>
#include <expected>
#include <fstream>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <stdexec/execution.hpp>
#include <exec/async_scope.hpp>
#include <exec/repeat_until.hpp>

#include <Thoth/Http/Client/Client.hpp>
#include <Thoth/NJson/Json.hpp>
#include <Thoth/Utils/Env.hpp>
#include <Thoth/Utils/Expected.hpp>

#include <Ganesha/Database.hpp>

#include <CrExtractor/Battle.hpp>
#include <CrExtractor/Player.hpp>
#include <CrExtractor/Card.hpp>
#include <CrExtractor/App.hpp>

#include <CrExtractor/Utils.hpp>

namespace NHttp = Thoth::Http;
namespace NJson = Thoth::NJson;

namespace rg = std::ranges;
namespace vs = std::views;

using NHttp::GetRequest;
using NHttp::GetResponse;

using NJson::Json;

using namespace std::literals;

namespace CrExtractor {

    namespace {
        using Result = std::expected<GetResponse, Thoth::ThothError>;

        constexpr size_t                    batchSize   { 16 };
        constexpr std::chrono::milliseconds requestGap  { 100 };
        constexpr int                       maxAttempts { 5 };

        auto Get(Hermes::FastIoLoop& io, std::string_view token, std::string path, std::chrono::milliseconds firstDelay) {
            struct State {
                int    attempt{};
                Result result{ Thoth::ThothUnex{ Thoth::GenericError{ "request not sent" } } };
            };
            auto state{ std::make_shared<State>() };

            auto once{ stdexec::just()
                | stdexec::let_value([&io, state, firstDelay] {
                      const auto delay{ state->attempt == 0 ? firstDelay : 500ms * (1 << (state->attempt - 1)) };
                      return io.GetScheduler().schedule_after(delay);
                  })
                | stdexec::let_value([&io, token{ std::string{ token } }, path{ std::move(path) }] {
                      auto request{ GetRequest::FromUrl(std::format(baseEndpoint, path)).value() };
                      request.headers.Authorization().Set(std::format("Bearer {}", token));
                      request.headers.Accept().Add(Thoth::Http::NHeaders::MimeTypes::appJson);

                      return NHttp::Client::AsyncSend(std::move(request), { .requestTimeout = 15s, .connectionTimeout = 10s,
                                                                            .handshakeTimeout = 10s, .ioLoop = &io });
                  })
                | stdexec::then([state](GetResponse&& response) { state->result = std::move(response); })
                | stdexec::upon_error([state]<typename T>(T&& error) {
                      if constexpr (std::same_as<std::remove_cvref_t<T>, Thoth::ThothError>)
                          state->result = std::unexpected{ error };
                      else
                          state->result = Thoth::ThothUnex{ Thoth::GenericError{ "unexpected exception" } };
                  })
                | stdexec::then([state]() -> bool {
                      const bool retry{ !state->result
                              || state->result->status == NHttp::StatusCodeEnum::TooManyRequests
                              || static_cast<int>(state->result->status) >= 500 };

                      return !(retry && ++state->attempt < maxAttempts);
                  }) };

            return std::move(once) | exec::repeat_until() | stdexec::then([state] { return std::move(state->result); });
        }

        std::vector<Result> GetAll(Hermes::FastIoLoop& io, std::string_view token, std::span<const std::string> paths) {
            std::vector<Result> results(paths.size(), Thoth::ThothUnex{ Thoth::GenericError{ "request not sent" } });

            exec::async_scope scope;
            for (size_t i{}; i < paths.size(); ++i)
                scope.spawn(Get(io, token, paths[i], requestGap * static_cast<int>(i))
                            | stdexec::then([&results, i](Result&& result) { results[i] = std::move(result); }));

            stdexec::sync_wait(scope.on_empty());
            return results;
        }

        Result GetOne(Hermes::FastIoLoop& io, std::string_view token, std::string path) {
            return std::move(GetAll(io, token, std::span{ &path, 1 }).front());
        }

        std::expected<std::vector<std::string>, std::string> FetchTopPlayers(Hermes::FastIoLoop& io, std::string_view token) {
            // TODO: FUTURE: search in "/locations/global/rankings/players?limit=1000" too (not now)

            return GetOne(io, token, "locations/global/pathoflegend/players?limit=1000")
                    .and_then(&GetResponse::EnsureSuccess)
                    .and_then(&GetResponse::AsJson<>)
                    .and_then(std::bind_back(&Json::GetAndMoveOrError, "items"))
                    .and_then(&Json::EnsureMovOrError<NJson::Array>)
                    .and_then([](NJson::Array&& items) {
                        return items
                            | vs::transform([](Json& j) {
                                return std::move(j).GetAndMoveOrError("tag")
                                    .and_then(&Json::EnsureMovOrError<NJson::String>)
                                    .transform(rg::to<std::string>());
                            })
                            | Thoth::Utils::collect;
                    })
                    .transform_error([](auto err) {
                        return std::format("An error occurred while fetching the top players: {}", err);
                    });
        }

        Thoth::ThothResult<std::vector<Card>> ParseCardList(Json&& list) {
            auto supportItems{ list.GetCopy("supportItems") };
            auto items       { list.GetCopy("items") };

            if (!supportItems || !items)
                return Thoth::ThothUnex{ Thoth::GenericError{ "invalid card list" } };

            std::vector<Card> cardsRes{};

            for (auto card : std::array{ vs::all(*supportItems), vs::all(*items) } | vs::join) {
                auto obj{ card.EnsureOrError<NJson::Object>() };
                if (!obj)
                    return std::unexpected{ std::move(obj).error() };

                const auto maxLevel{ card.GetCopyOrError("maxEvolutionLevel")
                            .and_then(&Utils::ParseInt).value_or(0) };

                const auto mask{ (maxLevel << 1) | 1 };

                for (uint64_t variant{}; mask >> variant; ++variant) {
                    if (((mask >> variant) & 1) == 0) continue;
                    (***obj)["evolutionLevel"] = variant;

                    if (auto parsed{ ParseCard(card) })
                        cardsRes.push_back(std::move(*parsed));
                    else
                        return std::unexpected{ std::move(parsed).error() };
                }
            }
            return cardsRes;
        }

        Thoth::ThothResult<std::vector<ParsedBattle>> ParseBattleList(const Json& list) {
            std::vector<ParsedBattle> battles{};

            for (const Json& entry : list) {
                const auto type{ entry.GetOrError("type").and_then(Utils::Str) };
                if (!type || !Utils::StrToEnum<Battle::TypeEnum>(*type))
                    continue;

                auto battle{ ParseBattle(entry) };
                if (!battle)
                    return std::unexpected{ std::move(battle).error() };
                battles.push_back(std::move(*battle));
            }
            return battles;
        }

        std::string EncodeTag(std::string_view tag) {
            std::string out{};
            for (const char c : tag) {
                if (c == '#') out += "%23";
                else          out += c;
            }
            return out;
        }
    }

    std::expected<int, std::string> App::operator()() const {
        const auto token{ Thoth::Utils::Env("CR_API_TOKEN") };
        if (!token)
            return std::unexpected{ "CR_API_TOKEN not defined in the \".env\" file" };

        Ganesha::Database db{ *path };
        db.CreateSchema<Card>();
        db.CreateSchema<Player>();
        db.CreateSchema<Battle>();
        db.CreateSchema<BattlePlayer>();
        db.CreateSchema<PlayerVisited>();

        Hermes::FastIoLoop io{ 1 };

        if (auto cards{ GetOne(io, *token, "cards").and_then(&GetResponse::EnsureSuccess)
                            .and_then(&GetResponse::AsJson<>).and_then(ParseCardList) }) {
            db.UpsertList(*cards);
            std::println("Card catalog saved: {} cards.", cards->size());
        } else {
            std::println(stderr, "[ERROR] card catalog unavailable: {}", cards.error());
            std::terminate();
        }

        const auto top1000{ FetchTopPlayers(io, *token) };
        if (!top1000)
            return std::unexpected{ std::format("failed to fetch the Top 1000: {}", top1000.error()) };
        std::println("Global Top loaded: {} players.", top1000->size());

        const size_t maxPlayers{ 1000 + *playerCount };

        std::unordered_set seen{ std::from_range, db.Get<PlayerVisited>() | vs::transform(&PlayerVisited::tag) };
        std::deque<std::string> queued{};

        std::vector<std::string> topTags{}; // TODO: FUTURE: conditional profile searching below top 1k
        for (auto& tag : *top1000)
            if (seen.insert(tag).second) {
                topTags.push_back(tag);
                queued.push_back(tag);
            }

        for (auto tag : db.Get<BattlePlayer>() | vs::transform([](const BattlePlayer& p) { return p.key.tag; })) {
            if (seen.size() >= maxPlayers) break;

            if (seen.insert(tag).second)
                queued.push_back(std::move(tag));
        }

        for (const auto chunk : topTags | vs::chunk(batchSize)) {
            const auto paths{ chunk | vs::transform([](const std::string& tag) { return std::format("players/{}", EncodeTag(tag)); })
                                    | rg::to<std::vector>() };

            auto results{ GetAll(io, *token, paths) };
            for (auto&& [tag, result] : vs::zip(chunk, results)) {
                auto player{ std::move(result).and_then(&GetResponse::EnsureSuccess)
                                .and_then(&GetResponse::AsJson<>).and_then(ParsePlayer) };

                if (player) db.Upsert(*player);
                else        std::println(stderr, "[WARNING] profile of {}: {}", tag, player.error());
            }
        }

        size_t processed{};
        while (!queued.empty()) {
            std::vector<std::string> tags{};
            while (!queued.empty() && tags.size() < batchSize) {
                tags.push_back(std::move(queued.front()));
                queued.pop_front();
            }

            const auto paths{ tags | vs::transform([](const std::string& tag) { return std::format("players/{}/battlelog", EncodeTag(tag)); })
                                   | rg::to<std::vector>() };

            auto results{ GetAll(io, *token, paths) };
            for (auto&& [tag, result] : vs::zip(tags, results)) {
                if (!result) {
                    std::println(stderr, "[WARNING] battle log of {}: {}", tag, result.error());
                    continue;
                }
                if (result->status == NHttp::StatusCodeEnum::NotFound) {
                    db.Upsert<PlayerVisited>({ tag });
                    continue;
                }

                auto response{ std::move(result).and_then(&GetResponse::EnsureSuccess) };
                auto battles{ response.and_then(&GetResponse::AsJson<>).and_then(ParseBattleList) };

                if (response && !battles)
                    std::ofstream{ std::format("failed_battlelog_{}.json", tag.substr(1)) } << response->body;
                if (!battles) {
                    std::println(stderr, "[WARNING] battle log of {}: {}", tag, battles.error());
                    continue;
                }

                db.Upsert<PlayerVisited>({ tag });
                for (const ParsedBattle& parsed : *battles) {
                    db.Upsert(parsed.battle);
                    for (const BattlePlayer& participant : parsed.players)
                        db.Upsert(participant);

                    const std::string& opponent{ parsed.players[1].key.tag };
                    if (seen.size() < maxPlayers && seen.insert(opponent).second)
                        queued.push_back(opponent);
                }

                if (++processed % 25 == 0)
                    std::println("[progress] {} players processed, {} queued.", processed, queued.size());
            }
        }

        std::println("Finished. {} unique battles, {} players, saved in '{}'.",
                     db.Count<Battle>(), db.Count<PlayerVisited>(), path->string());

        return 0;
    }

}
