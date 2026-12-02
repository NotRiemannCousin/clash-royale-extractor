cmake_minimum_required(VERSION 4.3)
project(ClashRoyaleExtractor LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(cmake/GetCPM.cmake)

CPMFindPackage(
        NAME                    Thoth
        VERSION                 0.6.0
        GITHUB_REPOSITORY       NotRiemannCousin/Thoth
        GIT_TAG                 v0.6.0
        FIND_PACKAGE_ARGUMENTS  "CONFIG"
)
CPMFindPackage(
        NAME                    Ogma
        GITHUB_REPOSITORY       NotRiemannCousin/Ogma
        GIT_TAG                 master
        FIND_PACKAGE_ARGUMENTS  "CONFIG"
)
CPMAddPackage(
        NAME                            SQLiteCpp
        GITHUB_REPOSITORY               SRombauts/SQLiteCpp
        GIT_TAG                         3.4.0
        OPTIONS
                "SQLITECPP_RUN_CPPLINT OFF"
                "SQLITECPP_RUN_CPPCHECK OFF"
                "SQLITECPP_BUILD_EXAMPLES OFF"
                "SQLITECPP_BUILD_TESTS OFF"
                "SQLITECPP_INTERNAL_SQLITE ON"
)

add_executable(ClashRoyaleExtractor
        src/App.cpp
        src/Battle.cpp
        src/Card.cpp
        src/Database.cpp
        src/main.cpp
        src/Player.cpp
)
target_include_directories(ClashRoyaleExtractor PRIVATE include)
target_link_libraries(ClashRoyaleExtractor PRIVATE
        Thoth::Thoth
        Ogma::Ogma
        SQLiteCpp
)

add_custom_command(
        TARGET ClashRoyaleExtractor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/.env"
        "$<TARGET_FILE_DIR:ClashRoyaleExtractor>/"
        COMMENT "Copying .env..."
        VERBATIM
)