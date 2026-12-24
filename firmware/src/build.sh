# compiles pages.c for the addresses given: build.sh code words fonts
set -e;cd "$(dirname "$0")"
Q=${Q:-$(ls -d ../private/tc/*/q32s)}
$Q/bin/cc -target q32s -Os -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -Wall -Wno-unused-function -c pages.c -o pages.o
cat > l.ld <<X
__addsf3 = 0x1E29948; __subsf3 = 0x1E2A03A; __mulsf3 = 0x1E29EF8; __divsf3 = 0x1E29B54; __floatunsisf = 0x1E29EA4; __floatsisf = 0x1E29E18; __fixunssfsi = 0x1E29DE2; __eqsf2 = 0x1E29AB2; __nesf2 = 0x1E29AB2; __lesf2 = 0x1E29AB2; __ltsf2 = 0x1E29AB2; __gesf2 = 0x1E29AF2; __gtsf2 = 0x1E29AF2; 
ENTRY(ui)
SECTIONS { .words $2 : { *(.text.command .text.dp_set .text.reply .text.pair_message .text.login_message .text.pair_screen .text.paint_pair .rodata.dp_table) *(.rodata.word*) *(.rodata.glyphs*) *(.rodata.fonts*) } .font $3 : { *(.rodata.bits*) } .text $1 : { *(.text.ui) *(.text*) *(.rodata*) } .data : { *(.data*) *(.bss*) *(COMMON) } /DISCARD/ : { *(.comment) *(.note*) } }
X
$Q/bin/ld --gc-sections -u splash -u cost_tail -u energy_add -u energy_zero -u clock_load -u module_frame -u bt_scan -u module_set -u module_query -u group_send -u ble_in -T l.ld -o pages.elf pages.o
for s in text font words;do $Q/bin/objcopy -O binary -j .$s pages.elf $s.bin;done
$Q/bin/nm pages.elf | grep -i " [db] " || true
ls -l text.bin words.bin font.bin; $Q/bin/objdump -h pages.elf | grep -E 'text|words|font|rodata|data'
