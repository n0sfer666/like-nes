.DEFAULT_GOAL := help
.PHONY: help build sdk check types lint owner-check owner-import preflight android-emu

ARGS :=
AVD :=

help:
	$(info make build          configure and build the engine, tools and tests)
	$(info make sdk            build the desktop SDK, including library.bundle)
	$(info make check          types and lint from .context/checks.json)
	$(info make owner-check    local checks and manual verification report)
	$(info make owner-import   import a clean-check report   ARGS=<report>)
	$(info make preflight      run the local engine checks)
	$(info make android-emu    boot an Android AVD unless adb already sees a device   AVD=name)
	@:

ifeq ($(OS),Windows_NT)

SHELL := cmd.exe
WIN := scripts\win-dev.bat

build sdk:
	@$(WIN) $@
owner-check:
	@$(WIN) check
check types lint owner-import preflight:
	@echo make $@: run scripts\win-dev.bat shell, then Git Bash: bash scripts/... & exit /b 1
android-emu:
	@echo make $@: mobile targets run on macOS only & exit /b 1

else

build sdk:
	@[ -f build/CMakeCache.txt ] || cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build $(if $(filter sdk,$@),--target like_nes_sdk)

check: types lint
types lint:
	@cmd=$$(python3 -c 'import json, sys; print(json.load(open(".context/checks.json", encoding="utf-8"))[sys.argv[1]])' $@) \
		&& echo "== $@: $$cmd" && bash -c "$$cmd"
owner-check:
	bash scripts/owner_check.sh
owner-import:
	bash scripts/owner_import.sh $(ARGS)
preflight:
	bash scripts/preflight.sh
android-emu:
	@[ "$$(uname -s)" = Darwin ] || { echo "make $@: mobile targets run on macOS only" >&2; exit 1; }
	bash scripts/android_emu.sh $(AVD)

endif
