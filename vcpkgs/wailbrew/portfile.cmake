set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)
# The .app bundle is a self-contained tool; do not rewrite its embedded RPATH.
set(VCPKG_FIXUP_MACHO_RPATH OFF)

if(NOT VCPKG_TARGET_IS_OSX)
    message(FATAL_ERROR "wailbrew: macOS-only port; use an osx triplet")
endif()
string(REGEX MATCH "^[^-]+" _WB_HOST_ARCH "${HOST_TRIPLET}")
if(NOT VCPKG_HOST_IS_OSX OR NOT "${_WB_HOST_ARCH}" STREQUAL "${VCPKG_TARGET_ARCHITECTURE}")
    message(FATAL_ERROR "wailbrew: builds must be native on macOS (no cross-compilation)")
endif()

# Build the latest tagged source; no prebuilt release app is downloaded.
set(_WB_VERSION "0.15.3")
set(_WB_GITHUB_HOST "https://gh-proxy.com/https://github.com")
set(_WB_SOURCE_SHA512 "c5ecb518cfdffa3b81c7427dac586e130e3fecc9161d92931643e1d94cf8e3e7104ac0c179c66948ef4f6c6f3c71bf2928d76388098539c1babde49f0604ee17")

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO wickenico/WailBrew
    REF "v${_WB_VERSION}"
    SHA512 "${_WB_SOURCE_SHA512}"
    HEAD_REF main
    GITHUB_HOST "${_WB_GITHUB_HOST}"
)

find_program(_WB_GO NAMES go REQUIRED)
execute_process(
    COMMAND "${_WB_GO}" version
    OUTPUT_VARIABLE _WB_GO_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _WB_GO_RESULT
)
if(NOT _WB_GO_RESULT EQUAL 0)
    message(FATAL_ERROR "wailbrew: unable to run the local Go compiler")
endif()
string(REGEX MATCH "go([0-9]+)\\.([0-9]+)\\.([0-9]+)" _WB_GO_MATCH "${_WB_GO_VERSION}")
if(NOT _WB_GO_MATCH)
    message(FATAL_ERROR "wailbrew: unable to parse Go version: ${_WB_GO_VERSION}")
endif()
if(CMAKE_MATCH_1 LESS 1 OR (CMAKE_MATCH_1 EQUAL 1 AND CMAKE_MATCH_2 LESS 25))
    message(FATAL_ERROR "wailbrew: Go >= 1.25 is required, found ${_WB_GO_VERSION}")
endif()

message(STATUS "wailbrew: Go version check passed: ${_WB_GO_VERSION} (>= 1.25, GOTOOLCHAIN=local)")

if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
    set(_WB_GOARCH "amd64")
elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
    set(_WB_GOARCH "arm64")
else()
    message(FATAL_ERROR "wailbrew: unsupported architecture: ${VCPKG_TARGET_ARCHITECTURE}")
endif()

set(_WB_BUILD_DIR "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel")
set(_WB_BINARY "${_WB_BUILD_DIR}/WailBrew")
set(_WB_GO_CACHE "${_WB_BUILD_DIR}/go-cache")
set(_WB_GO_MODCACHE "${CURRENT_BUILDTREES_DIR}/go-mod-cache")
file(MAKE_DIRECTORY "${_WB_BUILD_DIR}" "${_WB_GO_CACHE}" "${_WB_GO_MODCACHE}/cache/download")

# Go 1.25 cannot run on macOS 11 by itself, but CGO host objects built with
# -mmacosx-version-min=11.0 carry LC_BUILD_VERSION minos 11.0, which the Go
# linker reuses instead of its hardcoded 12.0.0 default (macho.go: domacho).
set(_WB_GO_ENV
    CGO_ENABLED=1
    GOOS=darwin
    GOARCH=${_WB_GOARCH}
    GOWORK=off
    GOTOOLCHAIN=local
    GOEXPERIMENT=jsonv2
    GOSUMDB=off
    GOPROXY=https://goproxy.cn,https://proxy.golang.org,direct
    GOFLAGS=-mod=mod
    GOCACHE=${_WB_GO_CACHE}
    GOMODCACHE=${_WB_GO_MODCACHE}
    MACOSX_DEPLOYMENT_TARGET=11.0
    CGO_CFLAGS=-mmacosx-version-min=11.0
    CGO_LDFLAGS=-mmacosx-version-min=11.0
)

# --- tangit-style Go 1.25 compatibility patch ---
macro(_wb_patch_go_directive _wbp_file)
    file(STRINGS "${_wbp_file}" _wbp_lines)
    set(_wbp_changed FALSE)
    set(_wbp_out "")
    foreach(_wbp_line IN LISTS _wbp_lines)
        if(_wbp_line MATCHES "^go 1\\.(26|27)(\\.[0-9]+)?$")
            list(APPEND _wbp_out "go 1.25")
            set(_wbp_changed TRUE)
        elseif(_wbp_line MATCHES "^toolchain ")
            set(_wbp_changed TRUE)
        else()
            list(APPEND _wbp_out "${_wbp_line}")
        endif()
    endforeach()
    if(_wbp_changed)
        string(REPLACE ";" "\n" _wbp_text "${_wbp_out}")
        file(WRITE "${_wbp_file}" "${_wbp_text}\n")
    endif()
endmacro()

macro(_wb_mod_file_valid _wbv_file _wbv_expected_module _wbv_out_var)
    set(${_wbv_out_var} FALSE)
    if(EXISTS "${_wbv_file}")
        file(STRINGS "${_wbv_file}" _wbv_head LIMIT_COUNT 20)
        foreach(_wbv_line IN LISTS _wbv_head)
            if(_wbv_line MATCHES "^module[ \t]+\\(")
                set(${_wbv_out_var} TRUE)
                break()
            elseif(_wbv_line MATCHES "^module[ \t]+([^ \t]+)")
                string(STRIP "${CMAKE_MATCH_1}" _wbv_declared)
                # go.mod permits quoted module paths (e.g. gopkg.in/yaml.v3).
                string(REGEX REPLACE "^\"(.*)\"$" "\\1" _wbv_declared "${_wbv_declared}")
                string(REGEX REPLACE "^`(.*)`$" "\\1" _wbv_declared "${_wbv_declared}")
                if("${_wbv_expected_module}" STREQUAL "" OR "${_wbv_declared}" STREQUAL "${_wbv_expected_module}")
                    set(${_wbv_out_var} TRUE)
                endif()
                break()
            endif()
        endforeach()
    endif()
endmacro()

_wb_patch_go_directive("${SOURCE_PATH}/go.mod")

# Keep a pristine go.sum: vcpkg reuses the source tree on retries.
set(_WB_GO_SUM_ORIG "${CURRENT_BUILDTREES_DIR}/go.sum.orig")
if(NOT EXISTS "${_WB_GO_SUM_ORIG}")
    file(STRINGS "${SOURCE_PATH}/go.sum" _wb_sum_probe REGEX "/go\\.mod h1:")
    list(LENGTH _wb_sum_probe _wb_sum_probe_n)
    if(_wb_sum_probe_n EQUAL 0)
        message(FATAL_ERROR
            "wailbrew: ${SOURCE_PATH}/go.sum has no /go.mod checksums; "
            "remove buildtrees/wailbrew and retry")
    endif()
    file(COPY "${SOURCE_PATH}/go.sum" DESTINATION "${CURRENT_BUILDTREES_DIR}")
    file(RENAME "${CURRENT_BUILDTREES_DIR}/go.sum" "${_WB_GO_SUM_ORIG}")
endif()

# Seed every go.mod in the pristine go.sum before Go reads it. Go 1.25 refuses
# to download modules whose own go.mod declares a newer toolchain.
message(STATUS "wailbrew: start downloading Go dependencies (first build may take a while)")
set(_WB_UPPER "A;B;C;D;E;F;G;H;I;J;K;L;M;N;O;P;Q;R;S;T;U;V;W;X;Y;Z")
file(STRINGS "${_WB_GO_SUM_ORIG}" _WB_SUM_LINES)
foreach(_wb_line IN LISTS _WB_SUM_LINES)
    if(_wb_line MATCHES "^([^ ]+) ([^ ]+)/go\\.mod h1:")
        set(_wb_mod "${CMAKE_MATCH_1}")
        set(_wb_ver "${CMAKE_MATCH_2}")
        set(_wb_esc "${_wb_mod}")
        foreach(_wb_upper IN LISTS _WB_UPPER)
            string(TOLOWER "${_wb_upper}" _wb_lower)
            string(REPLACE "${_wb_upper}" "!${_wb_lower}" _wb_esc "${_wb_esc}")
        endforeach()
        set(_wb_dest "${_WB_GO_MODCACHE}/cache/download/${_wb_esc}/@v/${_wb_ver}.mod")
        _wb_mod_file_valid("${_wb_dest}" "${_wb_mod}" _wb_mod_valid)
        if(NOT _wb_mod_valid)
            get_filename_component(_wb_dest_dir "${_wb_dest}" DIRECTORY)
            file(MAKE_DIRECTORY "${_wb_dest_dir}")
            foreach(_wb_proxy IN ITEMS https://goproxy.cn https://proxy.golang.org)
                file(DOWNLOAD "${_wb_proxy}/${_wb_esc}/@v/${_wb_ver}.mod" "${_wb_dest}"
                    TLS_VERIFY ON STATUS _wb_dl_status)
                list(GET _wb_dl_status 0 _wb_dl_code)
                _wb_mod_file_valid("${_wb_dest}" "${_wb_mod}" _wb_mod_valid)
                if(_wb_dl_code EQUAL 0 AND _wb_mod_valid)
                    break()
                endif()
                file(REMOVE "${_wb_dest}")
                set(_wb_mod_valid FALSE)
            endforeach()
            if(NOT _wb_mod_valid)
                message(FATAL_ERROR
                    "wailbrew: failed to download a valid ${_wb_mod}@${_wb_ver}.mod")
            endif()
        endif()
    endif()
endforeach()

file(GLOB_RECURSE _WB_CACHED_MODS "${_WB_GO_MODCACHE}/cache/download/*.mod")
foreach(_wb_file IN LISTS _WB_CACHED_MODS)
    _wb_patch_go_directive("${_wb_file}")
endforeach()

# Strip only /go.mod checksums; zip checksums stay untouched.
set(_WB_SUM_NEW "")
foreach(_wb_line IN LISTS _WB_SUM_LINES)
    if(NOT _wb_line MATCHES "/go\\.mod h1:")
        list(APPEND _WB_SUM_NEW "${_wb_line}")
    endif()
endforeach()
string(REPLACE ";" "\n" _WB_SUM_TEXT "${_WB_SUM_NEW}")
file(WRITE "${SOURCE_PATH}/go.sum" "${_WB_SUM_TEXT}\n")

vcpkg_execute_required_process(
    COMMAND "${CMAKE_COMMAND}" -E env ${_WB_GO_ENV}
        "${_WB_GO}" list -m all
    WORKING_DIRECTORY "${SOURCE_PATH}"
    LOGNAME wailbrew-go-list-macos
)

# Extract module zips, patching go.mod/toolchain from freshly extracted trees
# until no newer directives remain (Wails v3.1.0 ships go 1.26.0 + toolchain).
foreach(_wb_pass RANGE 1 8)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${_WB_GO_ENV}
            "${_WB_GO}" mod download all
        WORKING_DIRECTORY "${SOURCE_PATH}"
        RESULT_VARIABLE _wb_download_result
        OUTPUT_VARIABLE _wb_download_out
        ERROR_VARIABLE _wb_download_err
    )
    file(WRITE "${_WB_BUILD_DIR}/mod-download.log" "${_wb_download_out}${_wb_download_err}")
    file(CHMOD_RECURSE "${_WB_GO_MODCACHE}"
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                    GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    file(GLOB_RECURSE _WB_EXTRACTED_MODS "${_WB_GO_MODCACHE}/*/go.mod")
    set(_wb_high_go 0)
    foreach(_wb_file IN LISTS _WB_EXTRACTED_MODS)
        file(STRINGS "${_wb_file}" _wb_file_lines)
        foreach(_wb_fline IN LISTS _wb_file_lines)
            if(_wb_fline MATCHES "^go 1\\.(26|27)(\\.[0-9]+)?$" OR _wb_fline MATCHES "^toolchain ")
                math(EXPR _wb_high_go "${_wb_high_go}+1")
                break()
            endif()
        endforeach()
        if(_wb_high_go GREATER 0)
            _wb_patch_go_directive("${_wb_file}")
        endif()
    endforeach()
    if(_wb_high_go EQUAL 0 AND NOT "${_wb_download_err}" MATCHES "requires go >= 1\\.2[67]")
        break()
    endif()
endforeach()

# Wails v3.1.0 references SMAppService (macOS 13+ SDK) in its cgo autostart
# file. Guard the Objective-C blocks with the SDK version so builds with an
# older SDK fall back to the LaunchAgent path instead of failing to compile.
set(_WB_WAILS_AUTOSTART
    "${_WB_GO_MODCACHE}/github.com/wailsapp/wails/v3@v3.1.0/pkg/application/autostart_darwin_smappservice.go")
if(NOT EXISTS "${_WB_WAILS_AUTOSTART}")
    message(FATAL_ERROR "wailbrew: Wails autostart source not found: ${_WB_WAILS_AUTOSTART}")
endif()
file(READ "${_WB_WAILS_AUTOSTART}" _wb_autostart_src)
if(NOT _wb_autostart_src MATCHES "__MAC_OS_X_VERSION_MAX_ALLOWED >= 130000")
    string(REPLACE "\tif (@available(macOS 13.0, *)) {\n\t\t@autoreleasepool {"
                   "\n#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 130000\n\tif (@available(macOS 13.0, *)) {\n\t\t@autoreleasepool {"
                   _wb_autostart_src "${_wb_autostart_src}")
    string(REPLACE "\t}\n\treturn SMAS_UNAVAILABLE;"
                   "\t}\n#endif\n\treturn SMAS_UNAVAILABLE;"
                   _wb_autostart_src "${_wb_autostart_src}")
    string(REPLACE "\t}\n\treturn 0;"
                   "\t}\n#endif\n\treturn 0;"
                   _wb_autostart_src "${_wb_autostart_src}")
    if(NOT _wb_autostart_src MATCHES "#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 130000")
        message(FATAL_ERROR "wailbrew: failed to patch Wails SMAppService source")
    endif()
    file(CHMOD "${_WB_WAILS_AUTOSTART}"
        PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    file(WRITE "${_WB_WAILS_AUTOSTART}" "${_wb_autostart_src}")
endif()

# --- frontend (updainium-style macOS 11 adaptations) ---
find_program(_WB_NODE NAMES node REQUIRED)
execute_process(
    COMMAND "${_WB_NODE}" -p process.versions.node
    OUTPUT_VARIABLE _WB_NODE_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _WB_NODE_RESULT
)
if(NOT _WB_NODE_RESULT EQUAL 0)
    message(FATAL_ERROR "wailbrew: unable to run Node.js")
endif()
if(_WB_NODE_VERSION VERSION_LESS "20.19.0" OR _WB_NODE_VERSION VERSION_GREATER_EQUAL "24.0.0")
    message(FATAL_ERROR
        "wailbrew: need Node 20.19+ but <24 (use Node 22.x); "
        "Node 24+ binaries require macOS 13.5")
endif()

find_program(_WB_COREPACK NAMES corepack)
find_program(_WB_PNPM NAMES pnpm)
find_program(_WB_NPM NAMES npm)
if(_WB_COREPACK)
    set(_WB_PNPM_CMD "${_WB_COREPACK}" pnpm)
elseif(_WB_PNPM)
    set(_WB_PNPM_CMD "${_WB_PNPM}")
elseif(_WB_NPM)
    set(_WB_PNPM_CMD "${_WB_NPM}" exec --yes --package=pnpm@12.18.0 -- pnpm)
else()
    message(FATAL_ERROR
        "wailbrew: no pnpm found; install Node 22 with corepack, or install pnpm")
endif()

# Big Sur WKWebView is Safari 14. Vite 8 defaults to Safari 16.4 and React 19
# uses .at()/Object.hasOwn (Safari 15.4+); downlevel and polyfill before modules.
file(MAKE_DIRECTORY "${SOURCE_PATH}/frontend/public")
file(WRITE "${SOURCE_PATH}/frontend/public/legacy-polyfills.js" [[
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
    "${SOURCE_PATH}/frontend/index.html"
    "<script src=\"./src/main.tsx\" type=\"module\"></script>"
    "<script src=\"/legacy-polyfills.js\"></script>\n    <script src=\"./src/main.tsx\" type=\"module\"></script>"
)

vcpkg_replace_string(
    "${SOURCE_PATH}/build/darwin/Info.plist"
    "<string>12.0.0</string>"
    "<string>11.0.0</string>"
)
vcpkg_replace_string(
    "${SOURCE_PATH}/build/darwin/Taskfile.yml"
    "MACOS_MIN: \"12.0\""
    "MACOS_MIN: \"11.0\""
)

set(_WB_NPM_CACHE "${CURRENT_BUILDTREES_DIR}/npm-cache")
file(MAKE_DIRECTORY "${_WB_NPM_CACHE}")
vcpkg_execute_required_process(
    COMMAND "${CMAKE_COMMAND}" -E env
        "npm_config_cache=${_WB_NPM_CACHE}"
        ${_WB_PNPM_CMD} install --frozen-lockfile
    WORKING_DIRECTORY "${SOURCE_PATH}/frontend"
    LOGNAME wailbrew-pnpm-install-macos
)
vcpkg_execute_required_process(
    COMMAND "${CMAKE_COMMAND}" -E env
        "npm_config_cache=${_WB_NPM_CACHE}"
        ${_WB_PNPM_CMD} run build -- --target safari14
    WORKING_DIRECTORY "${SOURCE_PATH}/frontend"
    LOGNAME wailbrew-pnpm-build-macos
)
if(NOT EXISTS "${SOURCE_PATH}/frontend/dist/index.html")
    message(FATAL_ERROR "wailbrew: frontend build did not produce dist/index.html")
endif()

set(_WB_LDFLAGS "-w -s -X main.Version=${_WB_VERSION}")

vcpkg_execute_required_process(
    COMMAND "${CMAKE_COMMAND}" -E env ${_WB_GO_ENV}
        "${_WB_GO}" build -p 1 -tags production -trimpath -buildvcs=false
        -ldflags=${_WB_LDFLAGS}
        -o "${_WB_BINARY}" .
    WORKING_DIRECTORY "${SOURCE_PATH}"
    LOGNAME wailbrew-go-build-macos
)
if(NOT EXISTS "${_WB_BINARY}")
    message(FATAL_ERROR "wailbrew: expected binary was not produced")
endif()

# Assemble the .app directly from the source assets (no wails3 CLI download).
set(_WB_BUNDLE "${_WB_BUILD_DIR}/WailBrew.app")
file(REMOVE_RECURSE "${_WB_BUNDLE}")
file(MAKE_DIRECTORY "${_WB_BUNDLE}/Contents/MacOS" "${_WB_BUNDLE}/Contents/Resources")
file(COPY "${_WB_BINARY}" DESTINATION "${_WB_BUNDLE}/Contents/MacOS")
file(COPY "${SOURCE_PATH}/build/darwin/Info.plist" DESTINATION "${_WB_BUNDLE}/Contents")
file(COPY "${SOURCE_PATH}/build/darwin/icons.icns" DESTINATION "${_WB_BUNDLE}/Contents/Resources")

set(_WB_TOOLS "${CURRENT_PACKAGES_DIR}/tools/wailbrew")
file(MAKE_DIRECTORY "${_WB_TOOLS}")
file(COPY "${_WB_BUNDLE}" DESTINATION "${_WB_TOOLS}")
set(_WB_APP "${_WB_TOOLS}/WailBrew.app")

# file(COPY) drops the metadata sealed by the signature; re-sign the copy.
execute_process(
    COMMAND /usr/bin/xattr -cr "${_WB_APP}"
    RESULT_VARIABLE _wb_xattr_result )
if(NOT _wb_xattr_result EQUAL 0)
    message(FATAL_ERROR "wailbrew: xattr -cr failed for the installed app")
endif()
execute_process(
    COMMAND /usr/bin/codesign --force --deep --sign - "${_WB_APP}"
    RESULT_VARIABLE _wb_sign_result )
if(NOT _wb_sign_result EQUAL 0)
    message(FATAL_ERROR "wailbrew: ad-hoc codesign of the installed app failed")
endif()
execute_process(
    COMMAND /usr/bin/codesign --verify --deep --strict "${_WB_APP}"
    RESULT_VARIABLE _wb_verify_result )
if(NOT _wb_verify_result EQUAL 0)
    message(FATAL_ERROR "wailbrew: installed app signature verification failed")
endif()

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}" )
