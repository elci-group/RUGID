RUSTC ?= rustc
CXX ?= c++
HOST_GL_LIBS ?= -lEGL -lGLESv2
BUILD ?= build
HOST_GL_CFLAGS ?=

.PHONY: all test es2
all: $(BUILD)/tough-probe
$(BUILD):
	mkdir -p "$@"
$(BUILD)/tough-core.o: core/src/lib.rs | $(BUILD)
	$(RUSTC) --edition=2021 --crate-type lib -C panic=abort -C relocation-model=pic -C no-redzone=yes -O --emit=obj "$<" -o "$@"
$(BUILD)/tough-probe: probe/game.cpp probe/platform.hpp probe/fixture.hpp probe/static_cells.hpp probe/resident_actors.hpp probe/cooked_npc.hpp core/tough.h $(BUILD)/tough-core.o
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Werror $(CPPFLAGS) $(HOST_GL_CFLAGS) probe/game.cpp "$(BUILD)/tough-core.o" $(LDFLAGS) $(HOST_GL_LIBS) -o "$@"
$(BUILD)/core-tests: core/src/lib.rs | $(BUILD)
	$(RUSTC) --edition=2021 --test "$<" -o "$@"
test: $(BUILD)/core-tests all abi
	"$(BUILD)/core-tests"
	$(MAKE) es2
es2: all
	EGL_PLATFORM=surfaceless MESA_GLES_VERSION_OVERRIDE=2.0 MESA_SHADER_CACHE_DISABLE=true "$(BUILD)/tough-probe"
$(BUILD)/mesh-abi: tests/mesh-abi.c core/tough.h $(BUILD)/tough-core.o
	$(CC) -std=c11 -Wall -Wextra -Werror tests/mesh-abi.c "$(BUILD)/tough-core.o" -o "$@"

.PHONY: abi
abi: $(BUILD)/mesh-abi
	"$(BUILD)/mesh-abi"
