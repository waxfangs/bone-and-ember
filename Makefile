.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O2
CFLAGS += -Wall -std=gnu99 $(shell sdl2-config --cflags)
LDLIBS  = $(shell sdl2-config --libs) -lm
ifeq ($(shell uname -m),aarch64)
CFLAGS += -mcpu=cortex-a53
endif

SRC = main.c ui.c game.c gfx.c art.c figures.c audio.c
HDR = ui.h game.h gfx.h art.h audio.h

boneandember: $(SRC) $(HDR)
> $(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

port: boneandember
> rm -rf dist && mkdir -p dist/ports/boneandember
> cp BoneAndEmber.sh BoneAndEmber.sh.keys dist/ports/
> cp boneandember controls.cfg README.txt dist/ports/boneandember/
> chmod +x dist/ports/BoneAndEmber.sh dist/ports/boneandember/boneandember

clean:
> rm -rf boneandember dist

.PHONY: port clean
