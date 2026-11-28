set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)
# Prebuilt AppImages and .app bundles are self-contained tools; vcpkg must not
# rewrite their embedded RPATHs or invalidate their existing signatures.
set(VCPKG_FIXUP_ELF_RPATH OFF)
set(VCPKG_FIXUP_MACHO_RPATH OFF)

# Ombracrux is a Tauri GUI application, not a C/C++ library. It is installed
# under tools/ombracrux/; there are no headers or CMake targets.
set(_OMBRACUX_TAG "v0.3.0-beta")
set(_OMBRACUX_VERSION "0.3.0")
set(_OMBRACUX_RELEASE "https://gh-proxy.com/https://github.com/ABiswasDev/Ombracrux/releases/download/${_OMBRACUX_TAG}")
set(_OMBRACUX_SOURCE_SHA512 "4013a77c3d8d51760ca32ad79e9707fc9905b7a737d36012d86ddb84bc3bf0391fde9765cd31984269a54c8ec9595d3616eadacf15c99167452d37ea202e4964")

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO ABiswasDev/Ombracrux
    REF "${_OMBRACUX_TAG}"
    SHA512 "${_OMBRACUX_SOURCE_SHA512}"
    HEAD_REF main
    GITHUB_HOST "https://gh-proxy.com/https://github.com"
)

# vcpkg_download_distfile only verifies SHA512; the release page publishes
# SHA256 digests, so check both against the exact gh-proxy URL used here.
function(_ombracrux_download_asset _out_var _filename _sha512 _sha256)
    vcpkg_download_distfile(_asset
        URLS "${_OMBRACUX_RELEASE}/${_filename}"
        FILENAME "Ombracrux-${_OMBRACUX_VERSION}-${_filename}"
        SHA512 "${_sha512}"
    )
    file(SHA256 "${_asset}" _actual_sha256)
    if(NOT _actual_sha256 STREQUAL "${_sha256}")
        message(FATAL_ERROR "ombracrux: SHA256 mismatch for ${_filename}: ${_actual_sha256}")
    endif()
    set(${_out_var} "${_asset}" PARENT_SCOPE)
endfunction()

function(_ombracrux_sign_app _app)
    execute_process(
        COMMAND /usr/bin/codesign --force --deep --sign - "${_app}"
        RESULT_VARIABLE _sign_result
    )
    if(NOT _sign_result EQUAL 0)
        message(FATAL_ERROR "ombracrux: ad-hoc codesign failed for ${_app}")
    endif()
    execute_process(
        COMMAND /usr/bin/codesign --verify --deep --strict "${_app}"
        RESULT_VARIABLE _verify_result
    )
    if(NOT _verify_result EQUAL 0)
        message(FATAL_ERROR "ombracrux: signature verification failed for ${_app}")
    endif()
endfunction()

# Vite 8 needs Node 20.19+ / 22.12+, while Node 24 binaries require
# macOS 13.5. Older systems therefore need Node 20.19-20.x or 22.12-23.x.
function(_ombracrux_probe_node _out_ok _out_version _candidate)
    set(${_out_ok} FALSE PARENT_SCOPE)
    set(${_out_version} "" PARENT_SCOPE)
    if(NOT EXISTS "${_candidate}")
        return()
    endif()
    execute_process(
        COMMAND "${_candidate}" -p process.versions.node
        RESULT_VARIABLE _rc
        OUTPUT_VARIABLE _ver
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(NOT _rc EQUAL 0 OR NOT _ver MATCHES "^([0-9]+)\\.([0-9]+)")
        return()
    endif()
    set(_major "${CMAKE_MATCH_1}")
    set(_minor "${CMAKE_MATCH_2}")
    set(_ok FALSE)
    if(_major EQUAL 20 AND _minor GREATER_EQUAL 19)
        set(_ok TRUE)
    elseif(_major EQUAL 22 AND _minor GREATER_EQUAL 12)
        set(_ok TRUE)
    elseif(_major EQUAL 23)
        set(_ok TRUE)
    endif()
    set(${_out_ok} "${_ok}" PARENT_SCOPE)
    set(${_out_version} "${_ver}" PARENT_SCOPE)
endfunction()

set(_OMBRACUX_TOOLS "${CURRENT_PACKAGES_DIR}/tools/ombracrux")
file(MAKE_DIRECTORY "${_OMBRACUX_TOOLS}")

if(VCPKG_TARGET_IS_LINUX)
    if(NOT VCPKG_HOST_IS_LINUX OR NOT VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        message(FATAL_ERROR "ombracrux: native x64-linux only; cross-compilation is not supported")
    endif()

    # AppImage SHA512 measured from the gh-proxy URL; SHA256 is upstream's
    # published digest.
    _ombracrux_download_asset(_APPIMAGE "Ombracrux_0.3.0_amd64.AppImage"
        "56c3709aac53784304c7d80493234ec40647d07450695e5ac28e078ff89dde286c7afb9e12f3837d9c1f71d0f9e48ba5c4e814f9daef0a1538b989dc7b24787a"
        "5aa38ddd30f2c49674a38c35a009abe7d7f672ee9873164b3b6451d33594f91c"
    )
    file(INSTALL
        "${_APPIMAGE}"
        DESTINATION "${_OMBRACUX_TOOLS}"
        RENAME "Ombracrux.AppImage"
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )

elseif(VCPKG_TARGET_IS_WINDOWS)
    if(NOT VCPKG_HOST_IS_WINDOWS OR NOT VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        message(FATAL_ERROR "ombracrux: native x64-windows only; cross-compilation is not supported")
    endif()

    _ombracrux_download_asset(_MSI "Ombracrux_0.3.0_x64_en-US.msi"
        "2184bce2a57944b0b3e45d9b240f9ad495fe4ff02440ff5191a888723593dae6f4f5b3c579e920406333f35521f56d3b2a2e127da434f8608c8d3b44f40bc5fe"
        "b7efe19e95be8f384c8c252edd74511106f75494a4891a598666266ac05a9317"
    )

    # Administrative install extracts the payload without installing the app.
    set(_msi_root "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel/msi-root")
    file(REMOVE_RECURSE "${_msi_root}")
    file(MAKE_DIRECTORY "${_msi_root}")
    execute_process(
        COMMAND msiexec /a "${_MSI}" /qn TARGETDIR="${_msi_root}"
        RESULT_VARIABLE _msi_result
    )
    if(NOT _msi_result EQUAL 0)
        message(FATAL_ERROR "ombracrux: msiexec administrative install failed")
    endif()

    file(GLOB_RECURSE _exe_list "${_msi_root}/*.exe")
    set(_payload_dir "")
    foreach(_candidate IN LISTS _exe_list)
        if(_candidate MATCHES "Ombracrux\\.exe$")
            get_filename_component(_payload_dir "${_candidate}" DIRECTORY)
        endif()
    endforeach()
    if(_payload_dir STREQUAL "")
        message(FATAL_ERROR "ombracrux: Ombracrux.exe not found in extracted MSI")
    endif()
    file(INSTALL "${_payload_dir}/" DESTINATION "${_OMBRACUX_TOOLS}" USE_SOURCE_PERMISSIONS)

elseif(VCPKG_TARGET_IS_OSX)
    string(REGEX MATCH "^[^-]+" _host_arch "${HOST_TRIPLET}")
    if(NOT VCPKG_HOST_IS_OSX OR NOT "${_host_arch}" STREQUAL "${VCPKG_TARGET_ARCHITECTURE}")
        message(FATAL_ERROR "ombracrux: macOS builds must be native; cross-compilation is not supported")
    endif()

    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        # Upstream ships an arm64 .app bundle only.
        _ombracrux_download_asset(_APP_TAR "Ombracrux_aarch64.app.tar.gz"
            "739c610e89480f7add6a138166f10b4df43ad2cde34f59cdd8922376fb6ca36e47daf6fe64ef4fef75fb1633b9380ea397c7d1b5b4846187df8d970d9cfa7cba"
            "d1e3d8cbcea7e87aa52ffc4e40af6c7b187ba06d4a4c191452d04280f109fee0"
        )
        set(_extract_root "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel/app-extract")
        file(REMOVE_RECURSE "${_extract_root}")
        file(MAKE_DIRECTORY "${_extract_root}")
        vcpkg_execute_in_download_mode(
            COMMAND "${CMAKE_COMMAND}" -E tar xzf "${_APP_TAR}"
            WORKING_DIRECTORY "${_extract_root}"
        )
        set(_src_app "${_extract_root}/Ombracrux.app")

    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        # No x64 macOS asset upstream: build from source.
        set(_OMBRACUX_NODE "")
        set(_OMBRACUX_NODE_VERSION "")

        # The 'nodejs22' feature declares the host-tool dependency in the
        # manifest; it is used only when no usable system Node is found.
        if("nodejs22" IN_LIST FEATURES)
            foreach(_root IN ITEMS "${CURRENT_HOST_INSTALLED_DIR}/tools/nodejs22" "${CURRENT_INSTALLED_DIR}/tools/nodejs22")
                foreach(_candidate IN ITEMS "${_root}/bin/node" "${_root}/node.exe" "${_root}/node")
                    _ombracrux_probe_node(_ok _ver "${_candidate}")
                    if(_ok)
                        set(_OMBRACUX_NODE "${_candidate}")
                        set(_OMBRACUX_NODE_VERSION "${_ver}")
                        break()
                    endif()
                endforeach()
                if(_OMBRACUX_NODE)
                    break()
                endif()
            endforeach()
            if(NOT _OMBRACUX_NODE)
                message(FATAL_ERROR
                    "ombracrux: the 'nodejs22' feature is enabled but no usable "
                    "nodejs22 host tool was found. Check 'vcpkg list nodejs22'."
                )
            endif()
        endif()

        if(NOT _OMBRACUX_NODE)
            if(VCPKG_HOST_IS_WINDOWS)
                set(_path_entries "$ENV{PATH}")
            else()
                string(REPLACE ":" ";" _path_entries "$ENV{PATH}")
            endif()
            foreach(_dir IN LISTS _path_entries)
                if(_dir STREQUAL "" OR _dir STREQUAL ".")
                    continue()
                endif()
                foreach(_name IN ITEMS node node.exe)
                    _ombracrux_probe_node(_ok _ver "${_dir}/${_name}")
                    if(_ok)
                        set(_OMBRACUX_NODE "${_dir}/${_name}")
                        set(_OMBRACUX_NODE_VERSION "${_ver}")
                        break()
                    endif()
                endforeach()
                if(_OMBRACUX_NODE)
                    break()
                endif()
            endforeach()
        endif()
        if(NOT _OMBRACUX_NODE)
            message(FATAL_ERROR
                "ombracrux: no usable Node.js found (need 20.19+ or 22.12+, <24). "
                "Node 24 binaries require macOS 13.5; install Node 22 or enable "
                "the 'nodejs22' feature."
            )
        endif()

        get_filename_component(_node_dir "${_OMBRACUX_NODE}" DIRECTORY)
        set(_OMBRACUX_NPM "")
        foreach(_name IN ITEMS npm npm.cmd)
            if(EXISTS "${_node_dir}/${_name}")
                set(_OMBRACUX_NPM "${_node_dir}/${_name}")
                break()
            endif()
        endforeach()
        if(NOT _OMBRACUX_NPM)
            find_program(_OMBRACUX_NPM NAMES npm REQUIRED)
        endif()

        find_program(_OMBRACUX_CARGO NAMES cargo REQUIRED)
        execute_process(
            COMMAND "${_OMBRACUX_CARGO}" --version
            OUTPUT_VARIABLE _cargo_version
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _cargo_result
        )
        if(NOT _cargo_result EQUAL 0 OR NOT _cargo_version MATCHES "cargo ([0-9]+)\\.([0-9]+)")
            message(FATAL_ERROR "ombracrux: unable to determine the Rust version: ${_cargo_version}")
        endif()
        set(_cargo_major "${CMAKE_MATCH_1}")
        set(_cargo_minor "${CMAKE_MATCH_2}")
        if(_cargo_major LESS 1 OR (_cargo_major EQUAL 1 AND _cargo_minor LESS 85))
            message(FATAL_ERROR "ombracrux: Rust >= 1.85 is required (edition 2024): ${_cargo_version}")
        endif()

        # Big Sur's WKWebView is Safari 14. Vite 8 defaults to Safari 16.4 and
        # React 19 uses APIs added in Safari 15.4; downlevel the syntax and add
        # the missing runtime helpers before any module script runs.
        vcpkg_replace_string(
            "${SOURCE_PATH}/src-tauri/tauri.conf.json"
            "\"beforeBuildCommand\": \"npm run build\""
            "\"beforeBuildCommand\": \"npm run build -- --target safari14\""
        )
        vcpkg_replace_string(
            "${SOURCE_PATH}/src-tauri/tauri.conf.json"
            "\"targets\": \"all\","
            "\"targets\": \"all\",\n    \"macOS\": {\n      \"minimumSystemVersion\": \"11.0\"\n    },"
        )
        file(MAKE_DIRECTORY "${SOURCE_PATH}/public")
        file(WRITE "${SOURCE_PATH}/public/legacy-polyfills.js" [[
if (!Array.prototype.at) {
  Object.defineProperty(Array.prototype, "at", {
    configurable: true, writable: true,
    value: function (index) {
      var i = Number(index) | 0, len = this.length;
      var k = i < 0 ? len + i : i;
      return k < 0 || k >= len ? undefined : this[k];
    },
  });
}
if (!String.prototype.at) {
  Object.defineProperty(String.prototype, "at", {
    configurable: true, writable: true,
    value: function (index) {
      var s = String(this), i = Number(index) | 0, len = s.length;
      var k = i < 0 ? len + i : i;
      return k < 0 || k >= len ? undefined : s.charAt(k);
    },
  });
}
if (!Object.hasOwn) {
  Object.defineProperty(Object, "hasOwn", {
    configurable: true, writable: true,
    value: function (object, key) {
      return Object.prototype.hasOwnProperty.call(object, key);
    },
  });
}
]])
        vcpkg_replace_string(
            "${SOURCE_PATH}/index.html"
            "    <script type=\"module\" src=\"/src/main.tsx\"></script>"
            "    <script src=\"/legacy-polyfills.js\"></script>\n    <script type=\"module\" src=\"/src/main.tsx\"></script>"
        )

        set(_npm_cache "${CURRENT_BUILDTREES_DIR}/npm-cache")
        set(_cargo_home "${CURRENT_BUILDTREES_DIR}/cargo-home")
        file(MAKE_DIRECTORY "${_npm_cache}" "${_cargo_home}")
        set(_build_env
            "MACOSX_DEPLOYMENT_TARGET=11.0"
            "npm_config_cache=${_npm_cache}"
            "CARGO_HOME=${_cargo_home}"
            "NODE=${_OMBRACUX_NODE}"
        )

        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E env ${_build_env}
                "${_OMBRACUX_NPM}" ci
            WORKING_DIRECTORY "${SOURCE_PATH}"
            RESULT_VARIABLE _npm_result
        )
        if(NOT _npm_result EQUAL 0)
            message(FATAL_ERROR "ombracrux: npm ci failed")
        endif()

        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E env ${_build_env}
                "${_OMBRACUX_NPM}" run tauri build -- --bundles app
            WORKING_DIRECTORY "${SOURCE_PATH}"
            RESULT_VARIABLE _tauri_result
        )
        if(NOT _tauri_result EQUAL 0)
            message(FATAL_ERROR "ombracrux: tauri build failed")
        endif()

        set(_src_app "${SOURCE_PATH}/src-tauri/target/release/bundle/macos/Ombracrux.app")
    else()
        message(FATAL_ERROR "ombracrux: unsupported macOS architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()

    if(NOT IS_DIRECTORY "${_src_app}")
        message(FATAL_ERROR "ombracrux: expected app bundle was not found: ${_src_app}")
    endif()
    file(COPY "${_src_app}" DESTINATION "${_OMBRACUX_TOOLS}")
    # CMake's file(COPY) drops the metadata sealed by the signature; the copied
    # app is then SIGKILLed at launch. Re-sign the installed copy.
    _ombracrux_sign_app("${_OMBRACUX_TOOLS}/Ombracrux.app")

else()
    message(FATAL_ERROR "ombracrux: unsupported target platform: ${TARGET_TRIPLET}")
endif()

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
