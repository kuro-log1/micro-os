# 소스 파일로 부팅 가능한 CD 이미지 micro.iso 만들기 (kernel/acpi.c가 더해졌어요)
#
# 규칙 하나는 이런 모양이에요.
#   만들 파일: 필요한 파일들
#   	만드는 명령        (명령 줄은 반드시 탭으로 시작해요)
# make는 맨 위 규칙(micro.iso)부터 보고, 필요한 파일이 없거나 더 새로우면 그 규칙을 먼저 돌려요.
# 파일이 하나 늘 때마다 아래에 그 파일의 규칙을 하나씩 적어요.

micro.iso: iso/boot/kernel.elf iso/boot/grub/grub.cfg
	grub-mkrescue -d /usr/lib/grub/i386-pc -o micro.iso iso

iso/boot/kernel.elf: build/boot/boot.o build/kernel/idt_asm.o build/kernel/timer.o \
    build/kernel/smbios.o build/kernel/pic.o build/kernel/panic.o \
    build/kernel/main.o build/kernel/idt.o build/kernel/bootinfo.o \
    build/kernel/acpi.o build/drivers/vga.o build/drivers/serial.o \
    build/drivers/mouse.o build/drivers/keyboard.o build/lib/string.o \
    build/lib/printf.o \
    linker.ld
	mkdir -p iso/boot
	ld -T linker.ld -m elf_x86_64 --nostdlib \
	    build/boot/boot.o build/kernel/idt_asm.o build/kernel/timer.o \
	    build/kernel/smbios.o build/kernel/pic.o build/kernel/panic.o \
	    build/kernel/main.o build/kernel/idt.o build/kernel/bootinfo.o \
	    build/kernel/acpi.o build/drivers/vga.o build/drivers/serial.o \
	    build/drivers/mouse.o build/drivers/keyboard.o build/lib/string.o \
	    build/lib/printf.o \
	    -o iso/boot/kernel.elf

build/boot/boot.o: boot/boot.s
	mkdir -p build/boot
	as --64 boot/boot.s -o build/boot/boot.o

# C 컴파일 옵션은 "배경"의 표에 하나씩 풀어 두었어요. 운영체제 없이 도는 코드라 붙는 옵션들이에요.
build/kernel/acpi.o: kernel/acpi.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/acpi.c -o build/kernel/acpi.o

build/kernel/bootinfo.o: kernel/bootinfo.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/bootinfo.c -o build/kernel/bootinfo.o

build/kernel/idt.o: kernel/idt.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/idt.c -o build/kernel/idt.o

build/kernel/idt_asm.o: kernel/idt_asm.s
	mkdir -p build/kernel
	as --64 kernel/idt_asm.s -o build/kernel/idt_asm.o

build/kernel/main.o: kernel/main.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/main.c -o build/kernel/main.o

build/kernel/panic.o: kernel/panic.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/panic.c -o build/kernel/panic.o

build/kernel/pic.o: kernel/pic.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/pic.c -o build/kernel/pic.o

build/kernel/smbios.o: kernel/smbios.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/smbios.c -o build/kernel/smbios.o

build/kernel/timer.o: kernel/timer.c
	mkdir -p build/kernel
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c kernel/timer.c -o build/kernel/timer.o

build/drivers/keyboard.o: drivers/keyboard.c
	mkdir -p build/drivers
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c drivers/keyboard.c -o build/drivers/keyboard.o

build/drivers/mouse.o: drivers/mouse.c
	mkdir -p build/drivers
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c drivers/mouse.c -o build/drivers/mouse.o

build/drivers/serial.o: drivers/serial.c
	mkdir -p build/drivers
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c drivers/serial.c -o build/drivers/serial.o

build/drivers/vga.o: drivers/vga.c
	mkdir -p build/drivers
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c drivers/vga.c -o build/drivers/vga.o

build/lib/printf.o: lib/printf.c
	mkdir -p build/lib
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c lib/printf.c -o build/lib/printf.o

build/lib/string.o: lib/string.c
	mkdir -p build/lib
	gcc -std=c11 -ffreestanding -O2 -Wall -Wextra \
	    -fno-builtin -fno-stack-protector -fno-pic -m64 -I. \
	    -fno-exceptions -fno-asynchronous-unwind-tables \
	    -mno-sse -mno-sse2 -mno-mmx -mno-avx -mno-red-zone \
	    -c lib/string.c -o build/lib/string.o

iso/boot/grub/grub.cfg: grub.cfg
	mkdir -p iso/boot/grub
	cp grub.cfg iso/boot/grub/grub.cfg

qemu: micro.iso
	qemu-system-x86_64 -cdrom micro.iso -m 512M -serial stdio

clean:
	rm -rf build iso micro.iso
