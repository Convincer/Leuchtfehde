CORE = $(wildcard core/*.c content/*.c audio/*.c graphics/*.c ui/*.c)
SHARED = $(CORE) platform/board_screen.c platform/input.c platform/profile.c platform/amiga/files.c platform/amiga/render.c
GAME = $(SHARED) platform/amiga/main.c platform/amiga/sound.c
FLAGS = -iquote . -iquote platform/amiga -DLF_AMIGA -std=gnu17 -O2 -Wall -Wextra
DEBUG ?= 0
ifeq ($(DEBUG),1)
FLAGS += -DLF_DEBUG -g
STRIP =
else
STRIP = -s
endif
.PHONY: amigaos3 amigaos4 test-amiga
amigaos3: CC = m68k-amigaos-gcc
amigaos3: ARCH = -m68020 -noixemul
amigaos3: OS = AmigaOS3
amigaos4: CC = ppc-amigaos-gcc
amigaos4: LIBS = -lauto
amigaos4: ARCH = -D__USE_INLINE__
amigaos4: OS = AmigaOS4
OUT = ../build/dist/$(OS)
amigaos3 amigaos4:
	mkdir -p $(OUT)/Leuchtfehde
	$(CC) $(FLAGS) $(ARCH) $(GAME) -o $(OUT)/Leuchtfehde/Leuchtfehde -lm $(LIBS) $(STRIP)
	python3 ../tools/package_amiga.py $(OUT)/Leuchtfehde
	cd $(OUT) && zip -q -FS -r Leuchtfehde-$(OS).zip Leuchtfehde/Leuchtfehde* Leuchtfehde/assets Leuchtfehde/ReadMe
	python3 ../tools/verify_amiga.py $(OUT)/Leuchtfehde-$(OS).zip $(OS)
test-amiga:
	mkdir -p ../build/amiga-test
	python3 ../tools/package_amiga.py ../build/amiga-test
	gcc $(FLAGS) $(SHARED) ../tests/amiga_test.c -o ../build/amiga-test/test -lm
	cd ../build/amiga-test && ./test
