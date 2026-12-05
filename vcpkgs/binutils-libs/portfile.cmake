set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_ONLY_RELEASE_CRT enabled)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# binutils-libs packages components from a single GNU binutils 2.46.1 tree:
#   - libiberty: static, PIC (libiberty.a)
#   - libsframe: shared, private dependency of BFD (libsframe.so.3)
#   - BFD: shared, versioned SONAME (libbfd-2.46.1.so) + libbfd.so link
#
# libiberty is intentionally static: upstream does not support building
# libiberty as a shared library. BFD is shared because this port was requested
# as a shared-library package. BFD's ABI is tied to the binutils release.
#
# Windows: MinGW only. Upstream binutils/BFD does not support MSVC.
# Android: requires a dynamic Android triplet; stock vcpkg Android triplets are
# static, so this port declares !static in vcpkg.json.
#
# SHA512 measured from the GNU binutils 2.46.1 tarball.
vcpkg_download_distfile(ARCHIVE
    URLS
        "https://ftp.gnu.org/gnu/binutils/binutils-2.46.1.tar.xz"
        "https://ftpmirror.gnu.org/binutils/binutils-2.46.1.tar.xz"
    FILENAME "binutils-2.46.1.tar.xz"
    SHA512 a5c65e56e400ed3fb8906a995dbb93eb5bea54b16344244653d7f44ef29ceb60270da263b19d25302c37759784e14fcb4b9421b29e0e2c7f450bd99f6bb4595c
)

vcpkg_extract_source_archive(
    SOURCE_PATH
    ARCHIVE "${ARCHIVE}"
)

# libtool on MinGW needs -no-undefined to emit a DLL for libsframe.
# Patch Makefile.in, not the build-tree Makefile: the latter is generated only
# when make reaches configure-libsframe.
if(VCPKG_TARGET_IS_WINDOWS)
    vcpkg_replace_string(
        "${SOURCE_PATH}/libsframe/Makefile.in"
        "libsframe_la_LDFLAGS = $(libsframe_version_info) $(libsframe_version_script)"
        "libsframe_la_LDFLAGS = -no-undefined $(libsframe_version_info) $(libsframe_version_script)"
    )
endif()

vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

if(VCPKG_TARGET_IS_WINDOWS AND NOT VCPKG_TARGET_IS_MINGW)
    message(FATAL_ERROR
        "binutils-libs supports Windows through MinGW triplets only; upstream "
        "binutils/BFD does not support MSVC.")
endif()

# ---------------------------------------------------------------------------
# Single top-level configure for all three components.
#
# Building BFD from the top level is required because bfd/Makefile expects a
# sibling ../libsframe/libsframe.la. The top-level Makefile also creates the
# out-of-tree bfd/doc directory; standalone BFD builds fail on doc/bfd.stamp.
# ---------------------------------------------------------------------------
set(CPPFLAGS "-I${CURRENT_PACKAGES_DIR}/include -I${CURRENT_INSTALLED_DIR}/include")
set(LDFLAGS "-L${CURRENT_PACKAGES_DIR}/lib -L${CURRENT_INSTALLED_DIR}/lib")
set(ENV{CPPFLAGS} "${CPPFLAGS}")
set(ENV{LDFLAGS} "${LDFLAGS}")

# vcpkg intentionally replaces CC_FOR_BUILD with a fake "true" command for
# --host builds. BFD needs a real build compiler for bfd/doc/chew, and its
# *_FOR_BUILD flags must not contain target flags.
find_program(_HOST_CC NAMES cc gcc clang)
if(NOT _HOST_CC)
    message(FATAL_ERROR
        "binutils-libs needs a native host C compiler for build-time tools")
endif()
set(CC_FOR_BUILD "${_HOST_CC}")
set(CFLAGS_FOR_BUILD "-O2")
set(CPPFLAGS_FOR_BUILD "")
set(LDFLAGS_FOR_BUILD "")
set(ENV{CC_FOR_BUILD} "${CC_FOR_BUILD}")
set(ENV{CFLAGS_FOR_BUILD} "${CFLAGS_FOR_BUILD}")
set(ENV{CPPFLAGS_FOR_BUILD} "${CPPFLAGS_FOR_BUILD}")
set(ENV{LDFLAGS_FOR_BUILD} "${LDFLAGS_FOR_BUILD}")

vcpkg_configure_make(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        --disable-nls
        --disable-werror
        --enable-shared
        --disable-static
        --enable-install-libiberty
        --with-system-zlib
        --without-zstd
        # zstd is intentionally disabled. If re-enabled later, use the
        # gh-proxy-prefixed GitHub archive:
        # https://gh-proxy.com/https://github.com/facebook/zstd/archive/v1.5.7.tar.gz
        # FILENAME: facebook-zstd-v1.5.7.tar.gz
        --disable-gprofng
        --disable-gold
    OPTIONS_RELEASE
        "CFLAGS=-fPIC"
    CONFIGURE_ENVIRONMENT_VARIABLES
        CPPFLAGS
        LDFLAGS
        CC_FOR_BUILD
        CFLAGS_FOR_BUILD
        CPPFLAGS_FOR_BUILD
        LDFLAGS_FOR_BUILD
)

# Safety net for the upstream doc/bfd.stamp rule, which only touches the file.
file(MAKE_DIRECTORY
    "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel/bfd/doc")



# Build all components first. Do NOT install per component: vcpkg_build_make's
# ENABLE_INSTALL path renames CURRENT_PACKAGES_DIR after each install and would
# discard the previously installed components.
vcpkg_build_make(BUILD_TARGET "all-libiberty")
vcpkg_build_make(BUILD_TARGET "all-libsframe")
vcpkg_build_make(BUILD_TARGET "all-bfd")

# Install all components in one make invocation, then apply vcpkg's single
# nested-prefix rewrite.
vcpkg_execute_required_process(
    COMMAND make
        install-libiberty
        install-libsframe
        install-bfd
        DESTDIR=${CURRENT_PACKAGES_DIR}
    WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel"
    LOGNAME "install-${TARGET_TRIPLET}-rel"
)

set(_pkg_tmp "${CURRENT_PACKAGES_DIR}_tmp")
file(REMOVE_RECURSE "${_pkg_tmp}")
file(RENAME "${CURRENT_PACKAGES_DIR}" "${_pkg_tmp}")
if(EXISTS "${_pkg_tmp}${CURRENT_INSTALLED_DIR}")
    file(RENAME "${_pkg_tmp}${CURRENT_INSTALLED_DIR}" "${CURRENT_PACKAGES_DIR}")
    file(REMOVE_RECURSE "${_pkg_tmp}")
else()
    file(RENAME "${_pkg_tmp}" "${CURRENT_PACKAGES_DIR}")
endif()

# Upstream installs libtool archives that embed absolute build-tree paths.
file(GLOB_RECURSE _la_files "${CURRENT_PACKAGES_DIR}/*.la")
if(_la_files)
    file(REMOVE ${_la_files})
endif()

# Keep libiberty static. Remove libbfd/libsframe static archives only when the
# corresponding shared library was actually produced; otherwise keep them so
# the package still contains usable libraries.
file(GLOB _bfd_shared
    "${CURRENT_PACKAGES_DIR}/lib/libbfd.dll.a"
    "${CURRENT_PACKAGES_DIR}/lib/libbfd-*.so"
    "${CURRENT_PACKAGES_DIR}/lib/libbfd-*.dylib"
)
if(_bfd_shared)
    file(REMOVE "${CURRENT_PACKAGES_DIR}/lib/libbfd.a")
endif()

file(GLOB _sframe_shared
    "${CURRENT_PACKAGES_DIR}/lib/libsframe.dll.a"
    "${CURRENT_PACKAGES_DIR}/lib/libsframe-*.so"
    "${CURRENT_PACKAGES_DIR}/lib/libsframe-*.dylib"
)
if(_sframe_shared)
    file(REMOVE "${CURRENT_PACKAGES_DIR}/lib/libsframe.a")
endif()

# Keep linker-name symlinks if upstream only installed versioned libraries.
if(VCPKG_TARGET_IS_LINUX)
    set(_shared_suffix ".so")
elseif(VCPKG_TARGET_IS_OSX)
    set(_shared_suffix ".dylib")
endif()
if(DEFINED _shared_suffix)
    file(GLOB _bfd_versioned "${CURRENT_PACKAGES_DIR}/lib/libbfd-*${_shared_suffix}")
    if(_bfd_versioned)
        list(GET _bfd_versioned 0 _bfd_first)
        get_filename_component(_bfd_name "${_bfd_first}" NAME)
        if(NOT EXISTS "${CURRENT_PACKAGES_DIR}/lib/libbfd${_shared_suffix}")
            file(CREATE_LINK "${_bfd_name}"
                "${CURRENT_PACKAGES_DIR}/lib/libbfd${_shared_suffix}" SYMBOLIC)
        endif()
    endif()
    file(GLOB _sframe_versioned "${CURRENT_PACKAGES_DIR}/lib/libsframe*${_shared_suffix}")
    if(_sframe_versioned)
        list(GET _sframe_versioned 0 _sframe_first)
        get_filename_component(_sframe_name "${_sframe_first}" NAME)
        if(NOT EXISTS "${CURRENT_PACKAGES_DIR}/lib/libsframe${_shared_suffix}")
            file(CREATE_LINK "${_sframe_name}"
                "${CURRENT_PACKAGES_DIR}/lib/libsframe${_shared_suffix}" SYMBOLIC)
        endif()
    endif()
endif()

if(VCPKG_TARGET_IS_WINDOWS)
    vcpkg_copy_pdbs()
endif()

vcpkg_fixup_pkgconfig()

vcpkg_install_copyright(FILE_LIST
    "${SOURCE_PATH}/COPYING"
    "${SOURCE_PATH}/bfd/COPYING"
    "${SOURCE_PATH}/libiberty/COPYING.LIB"
)

file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
