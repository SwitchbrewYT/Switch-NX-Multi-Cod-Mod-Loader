.RECIPEPREFIX := >
P := $(DEVKITPRO)/portlibs/switch
NX := $(DEVKITPRO)/libnx
T := $(DEVKITPRO)/tools/bin
CC := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc
N := mw2-patch-loader

all:
> $(CC) -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -O2 -D__SWITCH__ -I$(P)/include -I$(P)/include/SDL2 -I$(NX)/include main.c -o $(N).elf -specs=$(NX)/switch.specs -L$(P)/lib -L$(NX)/lib `$(P)/bin/aarch64-none-elf-pkg-config --static --libs SDL2_image SDL2_ttf sdl2` -lnx -lm
> $(T)/nacptool --create "Switch NX MW2 Loader" "SwitchBrewYT" "1.0.2" $(N).nacp
> $(T)/elf2nro $(N).elf $(N).nro --nacp=$(N).nacp --icon=icon.jpg
