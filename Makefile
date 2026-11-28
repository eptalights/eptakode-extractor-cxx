CXX = g++
CXXFLAGS = -fPIC
LDFLAGS = -shared
SRC_DIR = src
EXT_DIR = $(SRC_DIR)/ext
BIN_DIR = bin

# Flags for the C++ compiler: enable C++11 and all the warnings, -fno-rtti is required for GCC plugins
CXXFLAGS += -std=c++11 -Wall -fno-rtti 
# Workaround for an issue of -std=c++11 and the current GCC headers
CXXFLAGS += -Wno-literal-suffix
# Auto-generate header dependency files
CXXFLAGS += -MMD -MP

# Determine the plugin-dir and add it to the flags
PLUGINDIR=$(shell $(CXX) -print-file-name=plugin)
CXXFLAGS += -I$(PLUGINDIR)/include

# Source files
SRCS = $(SRC_DIR)/gimple_extractor.cc $(SRC_DIR)/gimple_tree_dump.cc \
       $(SRC_DIR)/data_formatter.cc $(SRC_DIR)/data_formatter_json.cc $(SRC_DIR)/data_formatter_msgpack.cc
CPP_SRCS = $(EXT_DIR)/json11.cpp $(EXT_DIR)/msgpack11.cpp $(EXT_DIR)/base64.cpp

# Object files
CC_OBJS = $(SRCS:%.cc=$(BIN_DIR)/%.o)
CPP_OBJS = $(CPP_SRCS:%.cpp=$(BIN_DIR)/%.o)
OBJS = $(CC_OBJS) $(CPP_OBJS)
DEPS = $(OBJS:%.o=%.d)

# Target
TARGET = $(BIN_DIR)/eptakode_extractor_cxx.so

# Rules
all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

$(BIN_DIR)/%.o: %.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BIN_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -rf $(BIN_DIR)/*.so $(BIN_DIR)/src

-include $(DEPS)

check: $(TARGET)
	$(CXX) -fplugin=$(TARGET) -c -x c++ /dev/null -o /dev/null

docker-shell-16.1.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:16.1.0

docker-build-16.1.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:16.1.0

docker-shell-15.3.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:15.3.0

docker-build-15.3.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:15.3.0

docker-shell-14.1.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:14.1.0

docker-build-14.1.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:14.1.0

docker-shell-13.4.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:13.4.0

docker-build-13.4.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:13.4.0

docker-shell-13.2.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:13.2.0

docker-build-13.2.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:13.2.0

docker-shell-12.4.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:12.4.0

docker-build-12.4.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:12.4.0

docker-shell-11.4.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:11.4.0

docker-build-11.4.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:11.4.0

docker-shell-10.5.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:10.5.0

docker-build-10.5.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:10.5.0

docker-shell-10.4.0:
	docker run --rm -it --entrypoint /bin/bash -v ${PWD}/:/extractor_cxx gcc:10.4.0

docker-build-10.4.0:
	docker run --rm -it --entrypoint /extractor_cxx/build_plugin.sh -v ${PWD}/:/extractor_cxx gcc:10.4.0

.PHONY: all clean

# ---- agent-friendly Docker extraction (host needs only docker) ----
# make extract-image GCC_VERSION=13.3.0
# make extract-detect PROJECT=/path/to/c/project PACK=/path/to/out
# make extract-init   PROJECT=... PACK=...        (writes PACK/eptakode-extract.toml)
# make extract-run    PROJECT=... PACK=...        (build + extract + verify; last stdout line is a JSON verdict)
# make extract-verify PROJECT=... PACK=...
GCC_VERSION ?= 13.3.0
EXTRACT_IMAGE ?= eptakode-extract:gcc$(GCC_VERSION)

extract-image:
	docker build -f docker/Dockerfile --build-arg GCC_VERSION=$(GCC_VERSION) -t $(EXTRACT_IMAGE) .

extract-%:
	@test -n "$(PROJECT)" -a -n "$(PACK)" || { echo "usage: make extract-$* PROJECT=/path/to/c/project PACK=/path/for/output   (both are real folders you choose; see AGENTS.md)"; exit 4; }
	@GCC_VERSION=$(GCC_VERSION) EPTAKODE_IMAGE=$(EXTRACT_IMAGE) docker/extract.sh $* "$(PROJECT)" "$(PACK)" $(ARGS)

extract-test:
	cd extract && python3 -m unittest discover -s tests

.PHONY: extract-image extract-test
