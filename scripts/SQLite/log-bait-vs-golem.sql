WITH card_ids AS (
    SELECT
        MAX(CASE WHEN name = 'Golem'         THEN key_id END) AS golem_id,
        MAX(CASE WHEN name = 'Goblin Barrel' THEN key_id END) AS barrel_id,
        MAX(CASE WHEN name = 'Inferno Tower' THEN key_id END) AS inferno_id,
        MAX(CASE WHEN name = 'Tesla'         THEN key_id END) AS tesla_id,
        MAX(CASE WHEN name = 'Cannon'        THEN key_id END) AS cannon_id
    FROM Card
),
bait_ids AS (
    SELECT key_id AS id
    FROM Card
    WHERE name IN (
        'Princess', 'Goblin Gang', 'Dart Goblin', 'Skeleton Army',
        'Guards', 'Goblins', 'Spear Goblins', 'Skeleton Barrel',
        'Rascals', 'Wall Breakers', 'Suspicious Bush', 'Bats',
        'Minion Horde', 'Firecracker'
    )
),
building_ids AS (
    SELECT key_id AS id
    FROM Card
    WHERE type = 2
),
classified_decks AS (
    SELECT
        bp.key_battle AS battle,
        bp.key_tag    AS tag,
        (ci.golem_id   IN (bp.deck_0_id, bp.deck_1_id, bp.deck_2_id, bp.deck_3_id, bp.deck_4_id, bp.deck_5_id, bp.deck_6_id, bp.deck_7_id)) AS has_golem,
        (ci.barrel_id  IN (bp.deck_0_id, bp.deck_1_id, bp.deck_2_id, bp.deck_3_id, bp.deck_4_id, bp.deck_5_id, bp.deck_6_id, bp.deck_7_id)) AS has_barrel,
        (
            (bp.deck_0_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_1_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_2_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_3_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_4_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_5_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_6_id IN (SELECT id FROM bait_ids)) +
            (bp.deck_7_id IN (SELECT id FROM bait_ids))
        ) AS bait_count,
        (
            bp.deck_0_id IN (SELECT id FROM building_ids) OR
            bp.deck_1_id IN (SELECT id FROM building_ids) OR
            bp.deck_2_id IN (SELECT id FROM building_ids) OR
            bp.deck_3_id IN (SELECT id FROM building_ids) OR
            bp.deck_4_id IN (SELECT id FROM building_ids) OR
            bp.deck_5_id IN (SELECT id FROM building_ids) OR
            bp.deck_6_id IN (SELECT id FROM building_ids) OR
            bp.deck_7_id IN (SELECT id FROM building_ids)
        ) AS has_building,
        (ci.inferno_id IN (bp.deck_0_id, bp.deck_1_id, bp.deck_2_id, bp.deck_3_id, bp.deck_4_id, bp.deck_5_id, bp.deck_6_id, bp.deck_7_id)) AS has_inferno,
        (ci.tesla_id   IN (bp.deck_0_id, bp.deck_1_id, bp.deck_2_id, bp.deck_3_id, bp.deck_4_id, bp.deck_5_id, bp.deck_6_id, bp.deck_7_id)) AS has_tesla,
        (ci.cannon_id  IN (bp.deck_0_id, bp.deck_1_id, bp.deck_2_id, bp.deck_3_id, bp.deck_4_id, bp.deck_5_id, bp.deck_6_id, bp.deck_7_id)) AS has_cannon
    FROM BattlePlayer bp
    CROSS JOIN card_ids ci
),
matchups AS (
    SELECT
        (lb_bp.startingTrophies / 25) * 25 AS bin,
        (lb_bp.crowns > gl_bp.crowns)      AS lb_win,
        lb_d.has_building,
        lb_d.has_inferno,
        lb_d.has_tesla,
        lb_d.has_cannon
    FROM Battle b
    JOIN BattlePlayer lb_bp     ON lb_bp.key_battle = b.key
    JOIN BattlePlayer gl_bp     ON gl_bp.key_battle = b.key AND gl_bp.key_tag <> lb_bp.key_tag
    JOIN classified_decks lb_d  ON lb_d.battle = lb_bp.key_battle AND lb_d.tag = lb_bp.key_tag
    JOIN classified_decks gl_d  ON gl_d.battle = gl_bp.key_battle AND gl_d.tag = gl_bp.key_tag
    WHERE b.type = 0
      AND lb_bp.startingTrophies IS NOT NULL
      AND lb_bp.crowns <> gl_bp.crowns
      AND lb_d.has_barrel = 1 AND lb_d.bait_count >= 2 AND lb_d.has_golem = 0
      AND gl_d.has_golem = 1  AND NOT (gl_d.has_barrel = 1 AND gl_d.bait_count >= 2)
),
binned AS (
    SELECT
        bin,
        SUM(lb_win)                                             AS w_geral, COUNT(*)                                             AS n_geral,
        SUM(CASE WHEN has_building = 0 THEN lb_win ELSE 0 END)  AS w_sem,   COUNT(CASE WHEN has_building = 0 THEN 1 END)           AS n_sem,
        SUM(CASE WHEN has_inferno = 1  THEN lb_win ELSE 0 END)  AS w_inf,   COUNT(CASE WHEN has_inferno = 1  THEN 1 END)           AS n_inf,
        SUM(CASE WHEN has_tesla = 1    THEN lb_win ELSE 0 END)  AS w_tesla, COUNT(CASE WHEN has_tesla = 1    THEN 1 END)           AS n_tesla,
        SUM(CASE WHEN has_cannon = 1   THEN lb_win ELSE 0 END)  AS w_can,   COUNT(CASE WHEN has_cannon = 1   THEN 1 END)           AS n_can
    FROM matchups
    GROUP BY bin
),
windowed AS (
    SELECT
        bin AS medalhas,
        1.0 * SUM(w_geral) OVER w AS wg, SUM(n_geral) OVER w AS ng,
        1.0 * SUM(w_sem)   OVER w AS ws, SUM(n_sem)   OVER w AS ns,
        1.0 * SUM(w_inf)   OVER w AS wi, SUM(n_inf)   OVER w AS ni,
        1.0 * SUM(w_tesla) OVER w AS wt, SUM(n_tesla) OVER w AS nt,
        1.0 * SUM(w_can)   OVER w AS wc, SUM(n_can)   OVER w AS nc
    FROM binned
    WINDOW w AS (ORDER BY bin RANGE BETWEEN 100 PRECEDING AND 100 FOLLOWING)
),
stats AS (
    SELECT
        medalhas,
        -- All WR
        wg / NULLIF(ng, 0) AS p_g,
        (wg + 1.9208) / (ng + 3.8416) AS c_g,
        (1.96 * SQRT((wg * (ng - wg) / NULLIF(ng, 0)) + 0.9604)) / (ng + 3.8416) AS m_g,
        -- Without Building
        ws / NULLIF(ns, 0) AS p_s,
        (ws + 1.9208) / (ns + 3.8416) AS c_s,
        (1.96 * SQRT((ws * (ns - ws) / NULLIF(ns, 0)) + 0.9604)) / (ns + 3.8416) AS m_s,
        -- Infernal Tower
        wi / NULLIF(ni, 0) AS p_i,
        (wi + 1.9208) / (ni + 3.8416) AS c_i,
        (1.96 * SQRT((wi * (ni - wi) / NULLIF(ni, 0)) + 0.9604)) / (ni + 3.8416) AS m_i,
        -- Tesla
        wt / NULLIF(nt, 0) AS p_t,
        (wt + 1.9208) / (nt + 3.8416) AS c_t,
        (1.96 * SQRT((wt * (nt - wt) / NULLIF(nt, 0)) + 0.9604)) / (nt + 3.8416) AS m_t,
        -- Cannon
        wc / NULLIF(nc, 0) AS p_c,
        (wc + 1.9208) / (nc + 3.8416) AS c_c,
        (1.96 * SQRT((wc * (nc - wc) / NULLIF(nc, 0)) + 0.9604)) / (nc + 3.8416) AS m_c
    FROM windowed
    WHERE ng >= 20
)
SELECT
    medalhas AS "Medals",

    ROUND(p_g, 2)       AS "All WR",
    ROUND(c_g - m_g, 2) AS "All WR Low",
    ROUND(c_g + m_g, 2) AS "All WR High",

    ROUND(p_s, 2)       AS "WR without Building",
    ROUND(c_s - m_s, 2) AS "WR without Building Low",
    ROUND(c_s + m_s, 2) AS "WR without Building High",

    ROUND(p_i, 2)       AS "WR with Infernal Tower",
    ROUND(c_i - m_i, 2) AS "WR with Infernal Tower Low",
    ROUND(c_i + m_i, 2) AS "WR with Infernal Tower High",

	ROUND(p_t, 2)       AS "WR with Tesla",
    ROUND(c_t - m_t, 2) AS "WR with Tesla Low",
    ROUND(c_t + m_t, 2) AS "WR with Tesla High",

	ROUND(p_c, 2)       AS "WR with Cannon",
    ROUND(c_c - m_c, 2) AS "WR with Cannon Low",
    ROUND(c_c + m_c, 2) AS "WR with Cannon High"
FROM stats
ORDER BY medalhas;