# NanoKVM OS build entry points (soc/sg2002/llvm/README.md). WORK holds the
# compilers, the downloads and the outputs; use an absolute path without spaces.
.DEFAULT_GOAL := help
WORK ?= $(CURDIR)/build/work
# A new output directory each build (soc/sg2002/llvm/build refuses an existing one).
NK_OUT ?= $(WORK)/os
JOBS ?= $(shell nproc)
include soc/sg2002/llvm/release
LLVM = LLVM_ROOT="$(WORK)/compiler/LLVM-$(LLVM_VERSION)-Linux-X64" C906_ROOT="$(WORK)/c906/tool" \
	NK_DOWNLOADS="$(WORK)/downloads" NK_GIT_DOWNLOADS="$(WORK)/downloads" NK_OUT="$(NK_OUT)" JOBS="$(JOBS)" \
	bash soc/sg2002/llvm

.PHONY: help all platform release fetch payloads web

help:
	@echo "NanoKVM OS — LLVM build"
	@echo "  fetch     - Download and verify the compilers and sources, build the C906 compiler"
	@echo "  platform  - Every component, the APKs and an SD image signed with test keys"
	@echo "  payloads  - Every component only (what CI builds)"
	@echo "  web       - Build web/dist for frontend development"
	@echo "  WORK=$(WORK) NK_OUT=$(NK_OUT) JOBS=$(JOBS)"
	@echo "The Release workflow builds with -u and signs separately (platform/README.md)."

fetch:
	@bash soc/sg2002/llvm/fetch "$(WORK)"

all release platform:
	@$(LLVM)/build

payloads:
	@$(LLVM)/build --payloads

web:
	@cd web && pnpm install --frozen-lockfile && pnpm build
