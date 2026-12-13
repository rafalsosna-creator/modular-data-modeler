include(FetchContent)

# Use PostgreSQL's grammar without starting or connecting to a server.
FetchContent_Declare(mdm_pg_query
    URL https://codeload.github.com/pganalyze/libpg_query/tar.gz/refs/tags/18.1.0
    URL_HASH SHA256=2d3486cf6a9d3955b53e66235db39d62b54216c820cd392ab66dc842c5b1316d)
FetchContent_MakeAvailable(mdm_pg_query)

set(pg_query_dir "${mdm_pg_query_SOURCE_DIR}")
file(GLOB pg_query_sources "${pg_query_dir}/src/*.c" "${pg_query_dir}/src/postgres/*.c")
add_library(mdm_pg_query STATIC ${pg_query_sources}
    "${pg_query_dir}/vendor/xxhash/xxhash.c"
    "${pg_query_dir}/vendor/upb/upb.c"
    "${pg_query_dir}/vendor/upb/third_party/utf8_range/utf8_range.c"
    "${pg_query_dir}/protobuf/pg_query.upb_minitable.c")
set_target_properties(mdm_pg_query PROPERTIES AUTOMOC OFF POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
target_include_directories(mdm_pg_query SYSTEM PUBLIC "${pg_query_dir}" PRIVATE
    "${pg_query_dir}/src/include"
    "${pg_query_dir}/src/postgres/include"
    "${pg_query_dir}/vendor"
    "${pg_query_dir}/vendor/upb"
    "${pg_query_dir}/vendor/upb/third_party/utf8_range")
if(WIN32)
    target_include_directories(mdm_pg_query SYSTEM PRIVATE "${pg_query_dir}/src/postgres/include/port/win32")
endif()
if(MSVC)
    target_include_directories(mdm_pg_query SYSTEM PRIVATE "${pg_query_dir}/src/postgres/include/port/win32_msvc")
    target_compile_options(mdm_pg_query PRIVATE /UUNICODE /U_UNICODE)
else()
    target_compile_options(mdm_pg_query PRIVATE -fno-strict-aliasing -fwrapv)
    if(WIN32)
        target_compile_options(mdm_pg_query PRIVATE -UUNICODE -U_UNICODE)
    endif()
endif()

install(FILES "${pg_query_dir}/LICENSE" "${pg_query_dir}/src/postgres/COPYRIGHT"
    DESTINATION "${PGM_DOCDIR}/third-party/libpg_query")
install(FILES "${pg_query_dir}/vendor/upb/LICENSE"
    DESTINATION "${PGM_DOCDIR}/third-party/libpg_query" RENAME upb-LICENSE)
install(FILES "${pg_query_dir}/vendor/upb/third_party/utf8_range/LICENSE"
    DESTINATION "${PGM_DOCDIR}/third-party/libpg_query" RENAME utf8_range-LICENSE)
file(STRINGS "${pg_query_dir}/vendor/xxhash/xxhash.h" xxhash_license LIMIT_COUNT 29)
list(JOIN xxhash_license "\n" xxhash_license)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/xxhash-LICENSE" "${xxhash_license}\n")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/xxhash-LICENSE"
    DESTINATION "${PGM_DOCDIR}/third-party/libpg_query")
