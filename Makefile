# 소스 파일로 부팅 가능한 CD 이미지 micro.iso 만들기
#
# 1-2에서 손으로 쓴 파일은 셋이고, make가 만드는 파일은 넷이에요.
#
#   손으로 쓴 파일          make가 만드는 파일
#   boot/boot.s   --as-->  ① build/boot/boot.o        (기계어 조각, 아직 주소가 안 정해짐)
#   linker.ld     --ld-->  ② iso/boot/kernel.elf      (주소가 정해진 커널 파일. GRUB이 이걸 올림)
#   grub.cfg      --cp-->  ③ iso/boot/grub/grub.cfg   (GRUB 메뉴 설정. CD 안 자리로 복사)
#   iso/ 폴더 전체 --grub-mkrescue--> ④ micro.iso    (GRUB까지 들어간 부팅 CD 이미지)
#
# iso/ 폴더는 CD 안에 들어갈 내용을 미리 모아 두는 곳이에요.
# CD 안에서는 iso/가 뿌리(/)가 되어서, grub.cfg에 /boot/kernel.elf라고 적어요.
#
# 규칙 하나는 이런 모양이에요.
#   만들 파일: 필요한 파일들
#   	만드는 명령        (명령 줄은 반드시 탭으로 시작해요)
# make는 맨 위 규칙(micro.iso)부터 보고, 필요한 파일이 없거나 더 새로우면 그 규칙을 먼저 돌려요.
# 그래서 파일에는 ④ → ② → ① → ③ 순서로 적혀 있지만, 실제로는 ① → ② → ③ → ④ 순서로 만들어져요.
# 파일이 하나 늘 때마다 아래에 그 파일의 규칙을 하나씩 적어요.

# ④ 부팅 CD 이미지
#   iso/ 폴더 내용에 GRUB을 얹어 CD 이미지 하나로 묶어요.
#   -d /usr/lib/grub/i386-pc : BIOS로 켜는 GRUB만 넣어요 (UEFI용은 빼요).
micro.iso: iso/boot/kernel.elf iso/boot/grub/grub.cfg
	grub-mkrescue -d /usr/lib/grub/i386-pc -o micro.iso iso

# ② 커널 파일
#   boot.o를 linker.ld대로 배치해서(1MB에 놓고, 진입점은 _start) ELF 파일 하나로 만들어요.
#   -T linker.ld   : 배치 규칙 파일
#   -m elf_x86_64  : 64비트 x86용 ELF로 만들기
#   --nostdlib     : C 표준 라이브러리 같은 걸 찾지 않기 (커널엔 쓸 라이브러리가 없어요)
iso/boot/kernel.elf: build/boot/boot.o linker.ld
	mkdir -p iso/boot
	ld -T linker.ld -m elf_x86_64 --nostdlib \
	    build/boot/boot.o -o iso/boot/kernel.elf

# ① 기계어 조각 (오브젝트 파일)
#   어셈블리를 기계어로 바꿔요. 아직 "어느 주소에 놓일지"는 정해지지 않았어요. 그건 ②에서 ld가 정해요.
#   --64 : 64비트용 오브젝트로 만들기 (boot.s 안의 .code32 부분은 그래도 32비트 기계어로 나와요)
build/boot/boot.o: boot/boot.s
	mkdir -p build/boot
	as --64 boot/boot.s -o build/boot/boot.o

# ③ GRUB 메뉴 설정
#   GRUB은 CD 안의 /boot/grub/grub.cfg를 읽어요. 그 자리(iso/boot/grub/)로 복사해 둬요.
iso/boot/grub/grub.cfg: grub.cfg
	mkdir -p iso/boot/grub
	cp grub.cfg iso/boot/grub/grub.cfg

# 파일을 만들지 않는 규칙 두 개
#   make qemu  : CD 이미지를 QEMU에 넣고 켜기 (-serial stdio는 시리얼 출력을 이 터미널로)
#   make clean : make가 만든 파일 ①~④를 모두 지우기
qemu: micro.iso
	qemu-system-x86_64 -cdrom micro.iso -m 512M -serial stdio

# make clean: make가 만든 파일(build/, iso/, micro.iso)을 모두 지워 처음 상태로 돌려요
clean:
	rm -rf build iso micro.iso
