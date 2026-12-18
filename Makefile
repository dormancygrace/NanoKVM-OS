# NanoKVM OS build entry points. See soc/sg2002/llvm/README.md for the compilers
# and inputs, platform/README.md for the pinned sources and the image steps.
.DEFAULT_GOAL := help
# A new output directory each build (soc/sg2002/llvm/build refuses an existing one).
NK_OUT ?= build/llvm
NK_DOWNLOADS ?= build/downloads
# platform/build.sh fetch writes the verified sources to FETCH_OUT/downloads.
FETCH_OUT ?= build/platform
NK_GIT_DOWNLOADS ?= $(FETCH_OUT)/downloads
JOBS ?= $(shell nproc)
LLVM = NK_OUT="$(NK_OUT)" NK_DOWNLOADS="$(NK_DOWNLOADS)" NK_GIT_DOWNLOADS="$(NK_GIT_DOWNLOADS)" JOBS="$(JOBS)" \
	bash soc/sg2002/llvm

.PHONY: help all platform release fetch payloads web

help:
	@echo "NanoKVM OS — LLVM build (set LLVM_ROOT and C906_ROOT, soc/sg2002/llvm/README.md)"
	@echo "  fetch     - Download and verify the pinned platform sources into NK_GIT_DOWNLOADS"
	@echo "  platform  - Every component, the APKs and an SD image signed with the test key"
	@echo "  payloads  - Every component only (what CI builds)"
	@echo "  web       - Build web/dist for frontend development"
	@echo "  NK_OUT=$(NK_OUT) NK_DOWNLOADS=$(NK_DOWNLOADS) NK_GIT_DOWNLOADS=$(NK_GIT_DOWNLOADS) JOBS=$(JOBS)"
	@echo "Release images: platform/build.sh -o NK_OUT/boardbuild -e KEY packages rootfs image (platform/README.md)."

all release platform:
	@$(LLVM)/build

payloads:
	@$(LLVM)/build --payloads

fetch:
	@bash platform/build.sh -o "$(FETCH_OUT)" fetch

web:
	@cd web && pnpm install --frozen-lockfile && pnpm build
