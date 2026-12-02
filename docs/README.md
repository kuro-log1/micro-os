# micro-os 학습 가이드

x86-64 커널 하나를 아무것도 없는 상태에서 시작해, 셸에서 디스크의 프로그램을 `fork`·`exec`·`wait`로 띄우는 데까지 다섯 단계로 쌓아 올려요.
단계마다 브랜치가 하나씩 있고, 스텝마다 커밋이 하나씩, 그 커밋마다 `01-multiboot`~`18-shell-spawn`처럼 "번호-제목" 이름의 브랜치가 하나씩 있어요. 문서는 이 `main` 브랜치의 `docs/`에 모여 있어요.

## 다섯 단계

| 단계 | 브랜치 | 끝나면 되는 것 | 핵심 개념 | 문서 |
|---|---|---|---|---|
| 1 | `stage1-boot-interrupt` | 부팅해서 키보드로 친 글자를 화면에 찍음 | multiboot2, 롱 모드, VGA·시리얼, IDT, PIC, 타이머, 키보드, ACPI | [stage1-boot-interrupt.md](stage1-boot-interrupt.md) |
| 2 | `stage2-memory-process` | 커널 스레드를 번갈아 돌리고 셸에서 명령을 받음 | 물리 메모리 할당, 4단계 페이징, 힙, 컨텍스트 스위칭 | 작성 예정 |
| 3 | `stage3-usermode` | ring 3 코드가 시스템 콜로 커널에 write·exit를 부탁함 | 권한 링, GDT·TSS, `int 0x80`, U/S 비트, `iretq` | 작성 예정 |
| 4 | `stage4-disk-program` | 디스크에 있는 C 프로그램(ELF)을 읽어 실행함 | PCI, ATA PIO, ext2, ELF 로딩 | 작성 예정 |
| 5 | `stage5-unix-process` | 셸에서 `fork`·`exec`·`wait`로 프로그램을 띄움 | 파일 디스크립터, 주소 공간 복제·교체, 좀비 회수 | [stage5-unix-process.md](stage5-unix-process.md) |

브랜치는 한 줄로 이어져 있어요. 2단계 브랜치는 1단계 브랜치 위에 쌓여 있고, 5단계 브랜치는 1~5단계의 커밋을 모두 담고 있어요. 그래서 바로 앞 단계와 비교하면 그 단계에서 늘어난 코드만 보여요.

```sh
git diff stage1-boot-interrupt stage2-memory-process   # 2단계에서 늘어난 코드
git log --oneline stage5-unix-process                  # 전체 스텝 목록
```

스텝마다 브랜치가 있어서 `git checkout 03-long-mode`처럼 바로 옮겨 갈 수 있어요.

| 브랜치 | 스텝 |
|---|---|
| `01-multiboot`~`10-acpi` | 1단계 (01 multiboot 헤더와 빌드 … 10 ACPI 표 읽기) |
| `11-memory-process` | 2단계 메모리와 프로세스 (한 커밋) |
| `12-usermode` | 3단계 유저 모드 (한 커밋) |
| `13-disk-program` | 4단계 디스크와 프로그램 (한 커밋) |
| `14-fd`~`18-shell-spawn` | 5단계 (14 파일 디스크립터 … 18 셸에서 실행) |

커밋 메시지는 `stage: 1-3 64비트 롱 모드 진입 (Step 01-3)`처럼 되어 있어요. 괄호 안은 예전 23단계 구성(`step01-1-multiboot` ~ `step23-shell-spawn` 태그)의 번호예요.

## 공부하는 순서

단계마다 같은 순서를 권해요.

1. **문서 읽기**: 단계 문서를 처음부터 끝까지 읽어요. 장마다 첫 줄이 그 장의 결론이라, 첫 줄만 이어 읽어도 흐름이 보여요.
2. **스텝별로 코드 보기**: 스텝 브랜치를 하나씩 옮겨 가며(`git checkout 04-vga-serial`), 바로 앞 스텝과 `git diff 03-long-mode 04-vga-serial`로 비교해요.
3. **빌드해서 확인하기**: QEMU로 띄워서 문서의 "확인하기"에 적힌 출력이 정말 나오는지 봐요.
4. **직접 만들어 보기**: 여유가 있으면 앞 커밋으로 돌아가 혼자 구현한 뒤 다음 커밋과 비교해요.

코드 브랜치로 checkout하면 `docs/`가 사라져요. 문서는 GitHub에서 열어 두거나, 코드를 다른 폴더에 꺼내 놓고 보면 편해요.

```sh
git fetch origin
git worktree add ../micro-os-stage1 stage1-boot-interrupt   # 코드를 ../micro-os-stage1에 꺼냄
cd ../micro-os-stage1
git checkout 03-long-mode                                              # 원하는 스텝으로 이동
```

## 빌드와 실행

1단계의 Makefile은 변수 없이 리눅스 도구 이름(`gcc`, `as`, `ld`, `grub-mkrescue`)과 파일 이름을 그대로 적어 두어서 `make`만 치면 돼요.

```sh
make                                                          # 1단계
qemu-system-x86_64 -cdrom micro.iso -m 512M -serial stdio
```

2단계부터는 파일이 많아져서 Makefile이 변수와 패턴 규칙을 쓰고, 도구 이름도 macOS용(`x86_64-elf-gcc`, `i686-elf-grub-mkrescue`)으로 적혀 있어요. 리눅스에서는 도구 이름을 바꿔서 불러요.

```sh
make CC=gcc LD=ld AS=as MKRSC="grub-mkrescue -d /usr/lib/grub/i386-pc"   # 2단계부터
```

- **필요한 패키지** (Arch 기준): `gcc`, `binutils`, `grub`, `libisoburn`(xorriso), `qemu-system-x86`. `-d /usr/lib/grub/i386-pc`는 BIOS용 부팅 이미지만 만들라는 뜻이에요. 이걸 빼면 UEFI용 이미지까지 만들려다 `mtools`가 없을 때 실패해요.
- **`-serial stdio`**: 커널이 시리얼로 보내는 글자를 터미널에 찍어 줘요. 로그를 복사하거나 저장할 때 편해요.
- **`-smp 2`**: 코어를 2개로 띄워요. 1단계 마지막 스텝(ACPI)에서 코어 목록이 달라지는 걸 볼 수 있어요.

4단계부터는 유저 프로그램과 ext2 디스크 이미지가 더 필요해요.

```sh
make user "USERCC=gcc -static -no-pie -Wl,--build-id=none"     # diskfiles/에 init, hello, count 빌드
mkfs.ext2 -q -F -b 1024 -N 1024 -I 128 \
  -O ^resize_inode,^dir_index,^ext_attr -L micro-os -d diskfiles disk.img 16M
qemu-system-x86_64 -cdrom micro.iso -drive file=disk.img,format=raw,if=ide -m 512M -serial stdio
```

`mkfs.ext2`가 `128-byte inodes cannot handle dates beyond 2038` 경고를 내지만 무시해도 돼요. 커널의 ext2 드라이버가 128바이트 inode를 쓰기 때문에 일부러 고른 옵션이에요.

## 미리 알아 두면 좋은 것

몰라도 시작할 수 있어요. 1단계 문서의 "미리 알아 둘 것" 장이 16진수와 메모리 주소, 포인터와 비트 연산, 레지스터와 어셈블리를 처음부터 설명해요.
막히면 [OSDev Wiki](https://wiki.osdev.org), Intel SDM Vol. 3, MIT 6.S081의 xv6 교재를 참고하세요. 이 프로젝트의 많은 설계가 xv6와 닮아 있어요.

## 다음 계획

`todo.md`에 멀티코어(SMP) 로드맵이 있어요. 1단계 마지막 스텝에서 ACPI 표로 읽은 코어 목록과 APIC 주소를 써서, APIC 켜기 → 다른 코어 깨우기 → 스핀락 → 코어별 데이터 → SMP 스케줄러 순서로 이어 갈 예정이에요.
