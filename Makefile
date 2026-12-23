# export OO_PS4_TOOLCHAIN=/path/to/toolchain (OOSDK also accepted)
OOSDK ?= $(OO_PS4_TOOLCHAIN)
ifeq ($(strip $(OOSDK)),)
$(error Set OO_PS4_TOOLCHAIN or OOSDK)
endif

# orbis-clang if you have it, otherwise clang
CC    := $(shell command -v orbis-clang || echo clang)
LD     = ld.lld
FSELF  = $(OOSDK)/bin/linux/create-fself

CFLAGS = --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -Wall -Iinclude \
         -isysroot $(OOSDK) -isystem $(OOSDK)/include

# only libraries that exist in your SDK are linked (SceGxm is Vita-only)
WANT   = SceVideoOut SceGxm ScePad SceSysUtil SceKernel SceUserService SceNet SceLibKernel \
         SceSystemService SceSysmodule
LIBS   = -lc -lkernel $(foreach l,$(WANT),$(if $(wildcard $(OOSDK)/lib/lib$(l).*),-l$(l)))
LDFLAGS = -m elf_x86_64 -pie --script $(OOSDK)/link.x --eh-frame-hdr -L$(OOSDK)/lib

SRCS = main ui pad fs_utils log sysinfo cheat_medic torrent_reaper toxic_monitor save_grave
OBJS = $(SRCS:%=build/%.o)

ifeq ($(NO_STATFS),1)
CFLAGS += -DNO_STATFS
endif
# USE_LIBJBC=1: put the libjbc sources into ./libjbc
ifeq ($(USE_LIBJBC),1)
CFLAGS += -DUSE_LIBJBC -Ilibjbc
OBJS += $(patsubst libjbc/%,build/jbc_%.o,$(wildcard libjbc/*.c libjbc/*.s))
endif

all: eboot.bin

build:
	mkdir -p build
build/%.o: src/%.c $(wildcard src/*.h) | build
	$(CC) $(CFLAGS) -c $< -o $@
build/jbc_%.o: libjbc/% | build
	$(CC) $(CFLAGS) -c $< -o $@

eboot.bin: $(OBJS)
	$(LD) $(LDFLAGS) $(OOSDK)/lib/crt1.o $(OBJS) $(LIBS) -o build/APFS_HEN.elf
	$(FSELF) -in=build/APFS_HEN.elf -out=build/APFS_HEN.oelf --eboot $@ --paid 0x3800000000000011

clean:
	rm -rf build eboot.bin
.PHONY: all clean
