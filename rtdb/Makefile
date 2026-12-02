# rtdb 测试 Makefile
#
# 原则：测试程序只链接 -ldl（目标库在运行时由各 *_dyn.c dlopen 加载），
# 唯一例外 test_vte 需要链接 gtk+-3.0（窗口测试），但也不链 -lvte。
CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -D_POSIX_C_SOURCE=200809L -Itests
CXX     ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra
LDLIBS  ?= -ldl
BUILD   := tests/build

GTK3_CFLAGS := $(shell pkg-config --cflags gtk+-3.0 2>/dev/null)
GTK3_LIBS   := $(shell pkg-config --libs gtk+-3.0 2>/dev/null)

# mysql/pgsql 的封装层需要各自头文件路径（仅编译期，链接期仍不链目标库）
MYSQL_CFLAGS := $(shell pkg-config --cflags mariadb 2>/dev/null || \
                       pkg-config --cflags mysqlclient 2>/dev/null || \
                       echo -I/usr/include/mysql)
PGSQL_CFLAGS := $(shell pkg-config --cflags libpq 2>/dev/null)

# libyaml/libfyaml 只需要编译期头文件；tomlc17 上游无 pkg-config。
LIBYAML_CFLAGS  := $(shell pkg-config --cflags yaml-0.1 2>/dev/null)
LIBFYAML_CFLAGS := $(shell pkg-config --cflags libfyaml 2>/dev/null)
TOMLC17_CFLAGS  := $(if $(TOMLC17_INCLUDE_DIR),-I$(TOMLC17_INCLUDE_DIR),)
# libetpan2 只需要 2.x 编译期头文件；链接期仍不链目标库
LIBETPAN2_CFLAGS := $(if $(LIBETPAN2_INCLUDE_DIR),-I$(LIBETPAN2_INCLUDE_DIR),)
# dav1d 只需要编译期头文件；链接期仍不链目标库
DAV1D_CFLAGS := $(shell pkg-config --cflags dav1d 2>/dev/null)

TESTS := rclone python ruby guile vte notify dbus curl sqlite3 bdb \
         ffmpeg mpv clang mysql pgsql nghttp2 nghttp3 wasmtime wasmedge \
         libevent libuv libev \
         libxml2 expat tinyxml2 libetpan1 libetpan2 dav1d \
         gdbm lmdb leveldb \
         mxml opendal \
         md4c cmark gumbo lexbor libyaml libfyaml tomlc17 \
         protobuf-c thrift_c_glib libcbor tinycbor msgpack avro fastipc lcm tachyon nng mosquitto zmq libgccjit luajit mir lightning reproc fswatch \
         mbedtls wolfssl gnutls pcre2 tre re2

# 无环境依赖、可直接跑的集合（mysql/pgsql 无服务时自身 SKIP 退出 0）
RUN_SAFE := $(filter-out vte,$(TESTS))

.PHONY: all clean $(TESTS:%=run-%) run-all

all: $(TESTS:%=$(BUILD)/test_%)

# 每个 run-<name> 显式规则（phony 目标不做模式规则匹配）
# 每个 run-<name> 显式规则（phony 目标不做模式规则匹配）
# 特殊运行环境：vte→xvfb-run；notify/dbus→dbus-run-session
VTE_RUNNER   = xvfb-run -a
DBUS_RUNNER  = dbus-run-session --
define RUN_rule
run-$(1): $(BUILD)/test_$(1)
	$(RUNNER_$(1)) ./$$<
endef
RUNNER_vte = $(VTE_RUNNER)
RUNNER_notify = $(DBUS_RUNNER)
RUNNER_dbus = $(DBUS_RUNNER)
$(foreach t,$(TESTS),$(eval $(call RUN_rule,$(t))))

# 通用规则：tests/test_<name>.c + <name>_dyn.c，链 -ldl
$(BUILD)/test_%: tests/test_%.c %_dyn.c tests/test_common.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ $< $(word 2,$^) $(LDLIBS)

# re2 例外：wrapper 是 C 文件，测试是 C++ 文件；仍然只显式链 -ldl
$(BUILD)/test_re2: tests/test_re2.cpp re2_dyn.c tests/test_common.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c re2_dyn.c -o $(BUILD)/re2_dyn.o
	$(CXX) $(CXXFLAGS) -Itests -o $@ $< $(BUILD)/re2_dyn.o $(LDLIBS)

# vte 例外：GTK3 头文件与链接库，但仍然不链 -lvte
$(BUILD)/test_vte: tests/test_vte.c vte_dyn.c tests/test_common.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(GTK3_CFLAGS) -o $@ $< vte_dyn.c $(GTK3_LIBS) $(LDLIBS)

# mysql/pgsql：仅编译期头文件路径
$(BUILD)/test_mysql: CFLAGS += $(MYSQL_CFLAGS)
$(BUILD)/test_pgsql: CFLAGS += $(PGSQL_CFLAGS)

# libyaml/libfyaml/tomlc17：仅编译期头文件路径
$(BUILD)/test_libyaml: CFLAGS += $(LIBYAML_CFLAGS)
$(BUILD)/test_libfyaml: CFLAGS += $(LIBFYAML_CFLAGS)
$(BUILD)/test_tomlc17: CFLAGS += $(TOMLC17_CFLAGS)

# libetpan2：仅编译期头文件路径
$(BUILD)/test_libetpan2: CFLAGS += $(LIBETPAN2_CFLAGS)

# dav1d：仅编译期头文件路径
$(BUILD)/test_dav1d: CFLAGS += $(DAV1D_CFLAGS)

# fswatch：测试用 pthread 触发事件并停止监控
$(BUILD)/test_fswatch: CFLAGS += -pthread
$(BUILD)/test_fswatch: LDLIBS += -pthread

clean:
	rm -rf $(BUILD)

# 全部安全集合；vte 需要 X，放最后单独跑
run-all:
	@set -e; for t in $(RUN_SAFE); do \
	    echo "===== run-$$t ====="; \
	    $(MAKE) --no-print-directory run-$$t; \
	done; \
	echo "===== run-vte (xvfb) ====="; \
	$(MAKE) --no-print-directory run-vte
