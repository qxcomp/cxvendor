set(VCPKG_BUILD_TYPE release)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO smartnode/telebot
    REF "v${VERSION}"
    SHA512 225708b60da71e7f9428a39b17bd963f8b660fba3fac657333190080951d2f978d516dd9fe7d7f312f1dd597ec5f04cac2e0a38709e842ed7199b61775602727
    HEAD_REF master
    GITHUB_HOST "https://gh-proxy.com/https://github.com"
)

vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

# Upstream appends -Werror after the caller's flags, so any new warning from a
# rolling compiler breaks the build. Keep -Wall, drop -Werror. Also keep the
# library version in sync with the port version.
file(READ "${SOURCE_PATH}/CMakeLists.txt" _telebot_cmake)
string(REPLACE " -D_GNU_SOURCE -Werror -Wall" " -D_GNU_SOURCE -Wall" _telebot_cmake "${_telebot_cmake}")
string(REPLACE "SET(VERSION 10.4.1)" "SET(VERSION ${VERSION})" _telebot_cmake "${_telebot_cmake}")
file(WRITE "${SOURCE_PATH}/CMakeLists.txt" "${_telebot_cmake}")

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DTELEBOT_TRANSPORT=curl
        -DTELEBOT_BUILD_TESTS=OFF
        -DTELEBOT_BUILD_EXAMPLES=OFF
)

vcpkg_cmake_install()
vcpkg_fixup_pkgconfig()

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
