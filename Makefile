.DEFAULT_GOAL := build
GOALS := $(if $(MAKECMDGOALS),$(MAKECMDGOALS),build)

source_file = $(FILE)
ifeq ($(OS),Windows_NT)
source_file = $(subst \,/,$(FILE))
source_drive = $(filter %:,$(firstword $(subst /, ,$(source_file))))
endif
# Preserve spaces in FILE when forwarding an input from the caller's directory.
source_path = $(if $(or $(filter /%,$(firstword $(source_file))),$(source_drive)),$(source_file),$(CURDIR)/$(source_file))

.PHONY: $(GOALS) forward
$(GOALS): forward ;

forward:
	+$(MAKE) -C src $(GOALS) $(if $(FILE),FILE="$(source_path)")
