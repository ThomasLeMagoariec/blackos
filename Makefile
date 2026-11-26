# Directories
SRC_DIR := src
BUILD_DIR := build
ISO_DIR := $(BUILD_DIR)/iso
GRUB_DIR := $(ISO_DIR)/boot/grub

# Source files
CPP_SOURCES := $(wildcard $(SRC_DIR)/*.cpp) $(wildcard $(SRC_DIR)/mem/*.cpp) $(wildcard $(SRC_DIR)/math/*.cpp)
C_SOURCES := $(wildcard $(SRC_DIR)/*.c) $(wildcard $(SRC_DIR)/mem/*.c) $(wildcard $(SRC_DIR)/games/*.c) $(wildcard $(SRC_DIR)/games/tetris/*.c)


ASM_SOURCES := $(wildcard $(SRC_DIR)/*.asm)
LINKER_SCRIPT := $(SRC_DIR)/linker.ld

# Object files
CPP_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(BUILD_DIR)/%.o,$(CPP_SOURCES))
C_OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(C_SOURCES))
ASM_OBJS := $(patsubst $(SRC_DIR)/%.asm,$(BUILD_DIR)/%.o,$(ASM_SOURCES))
KERNEL_BIN := $(BUILD_DIR)/kernel.bin
ISO := $(BUILD_DIR)/kernel.iso
DISK_IMAGE := $(BUILD_DIR)/disk.img

# Compiler flags
CXXFLAGS := -m32 -ffreestanding -nostdlib -fno-pie -fno-pic -fno-exceptions -fno-rtti -mno-sse -mno-sse2 -mno-mmx -msoft-float
CFLAGS := -m32 -ffreestanding -nostdlib -fno-pie -fno-pic -mno-sse -mno-sse2 -mno-mmx -msoft-float
LDFLAGS := -m elf_i386 -T $(LINKER_SCRIPT)

all: $(ISO)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/math
	mkdir -p $(BUILD_DIR)/mem
	mkdir -p $(BUILD_DIR)/games
	mkdir -p $(BUILD_DIR)/games/tetris

# Compile C source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	gcc $(CFLAGS) -c $< -o $@

# Compile C++ source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	g++ $(CXXFLAGS) -c $< -o $@


# Compile ASM source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.asm | $(BUILD_DIR)
	nasm -f elf $< -o $@

# Link kernel binary
$(KERNEL_BIN): $(ASM_OBJS) $(C_OBJS) $(CPP_OBJS)
	ld $(LDFLAGS) $(ASM_OBJS) $(C_OBJS) $(CPP_OBJS) -o $(KERNEL_BIN)

# Build ISO with GRUB config
$(ISO): $(KERNEL_BIN)
	mkdir -p $(GRUB_DIR)
	cp $(KERNEL_BIN) $(ISO_DIR)/boot/kernel.bin
	printf '%s\n' \
	'insmod all_video' \
	'insmod gfxterm' \
	'insmod vbe' \
	'set gfxmode=800x600x24' \
	'set gfxpayload=800x600x24' \
	'terminal_output gfxterm' \
	'set menu_color_normal=green/black' \
	'menuentry "My Kernel" {' \
	'    multiboot /boot/kernel.bin' \
	'    boot' \
	'}' > $(GRUB_DIR)/grub.cfg
	grub-mkrescue -o $(ISO) $(ISO_DIR)

DISK_FILES := $(wildcard files/*)

$(DISK_IMAGE): $(DISK_FILES)
	dd if=/dev/zero of=$(DISK_IMAGE) bs=1M count=16
	mkfs.fat -F 12 $(DISK_IMAGE)
	$(if $(DISK_FILES),mcopy -i $(DISK_IMAGE) $(DISK_FILES) ::)

run: $(ISO) $(DISK_IMAGE)
	qemu-system-i386 \
		-cdrom $(ISO) \
		-drive file=$(DISK_IMAGE),format=raw,if=ide,index=0,media=disk \
		-boot order=d \
		-m 6G -debugcon stdio -vga vmware

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all run clean
