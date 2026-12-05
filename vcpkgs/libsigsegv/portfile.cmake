set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_ONLY_RELEASE_CRT enabled)

# GNU libsigsegv 2.16.
#
# Platform notes (verified against upstream 2.16):
#   - 2.16 adds 64-bit native Windows (windows-x86_64.c, windows-arm64.*).
#   - MinGW: PORTING lists i686-w64-mingw32 (2.13), x86_64-w64-mingw32 and
#     aarch64-w64-mingw32 (2.16).
#   - MSVC: upstream INSTALL.windows uses the automake compile/ar-lib wrappers;
#     vcpkg_configure_make provides the same wrappers for MSVC.
#   - Android: PORTING explicitly lists armv7 Android; arm64/x64 are expected
#     through the generic linux* paths but require build verification.
#
# SHA512 measured from the GNU libsigsegv 2.16 tarball.
vcpkg_download_distfile(ARCHIVE
    URLS
        "https://ftp.gnu.org/gnu/libsigsegv/libsigsegv-2.16.tar.gz"
        "https://ftpmirror.gnu.org/libsigsegv/libsigsegv-2.16.tar.gz"
    FILENAME "libsigsegv-2.16.tar.gz"
    SHA512 09cdf99b5003a8cf05513e2e1ea280bd02a4dc361e8573bdedbd29a8b4fd19406427a250a38ecc78eb712c2fd943962f6cc1426fe36b01edc9a964d2269e3525
)

vcpkg_extract_source_archive(
    SOURCE_PATH
    ARCHIVE "${ARCHIVE}"
)

set(_options --disable-dependency-tracking)
if(VCPKG_LIBRARY_LINKAGE STREQUAL "static")
    list(APPEND _options --disable-shared --enable-static)
else()
    list(APPEND _options --enable-shared --disable-static)
endif()

vcpkg_configure_make(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS ${_options}
)
vcpkg_install_make()

# Upstream installs libtool archives that embed absolute build-tree paths.
file(GLOB_RECURSE _la_files "${CURRENT_PACKAGES_DIR}/*.la")
if(_la_files)
    file(REMOVE ${_la_files})
endif()

if(VCPKG_TARGET_IS_WINDOWS)
    vcpkg_copy_pdbs()
endif()

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
