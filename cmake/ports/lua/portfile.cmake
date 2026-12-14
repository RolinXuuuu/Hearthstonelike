vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
vcpkg_download_distfile(archive
    URLS "https://www.lua.org/ftp/lua-5.4.9.tar.gz"
    FILENAME "lua-5.4.9.tar.gz"
    SHA512 b112bd3f0d47043568ef52928853ef692554378a5e368d420b589babf606a82ce05fca781f5401c3565171800b39322141ee500e53e813d1a4ccc5d3a05879b1)
file(SHA256 "${archive}" sha)
if(NOT sha STREQUAL "2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6")
  message(FATAL_ERROR "Lua 5.4.9 SHA256 mismatch")
endif()
vcpkg_extract_source_archive(source ARCHIVE "${archive}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt" DESTINATION "${source}")
vcpkg_cmake_configure(SOURCE_PATH "${source}")
vcpkg_cmake_install()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
vcpkg_install_copyright(FILE_LIST "${source}/doc/readme.html")
