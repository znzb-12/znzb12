#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
CubeMX regen 破坏修复器(幂等,可重复运行,没坏就什么都不改)

修复两件事:
  1. Makefile 被 regen 截断时,从 "# Generate dependency information" 锚点起
     重建尾部(LDFLAGS/DSP 库/构建规则/download 目标/.d include)
  2. 链接脚本堆栈被重置回 0x200/0x400 时,改回 0x5000/0x5000

用法:
  python tools/fix_regen.py [工程根目录]   # 缺省为脚本所在目录的上一级
"""
import os
import sys

ROOT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else \
       os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))

MAKEFILE = os.path.join(ROOT, 'Makefile')
LDSCRIPT = os.path.join(ROOT, 'STM32H723VGTx_FLASH.ld')

# Makefile 尾部(与历次手工修复的内容一致)
TAIL = [
    '',
    '#######################################',
    '# LDFLAGS',
    '#######################################',
    '# link script',
    'LDSCRIPT = STM32H723VGTx_FLASH.ld',
    '',
    '# libraries',
    '# CMSIS-DSP:QuaternionEKF/kalman_filter 深度依赖矩阵运算,必须链接预编译库',
    'LIBS = -lc -lm -lnosys -larm_cortexM7lfdp_math',
    'LIBDIR = -LDrivers/CMSIS/DSP/Lib/GCC',
    'LDFLAGS = $(MCU) -specs=nano.specs -T$(LDSCRIPT) $(LIBDIR) $(LIBS) -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections -u _printf_float',
    '',
    '# default action: build all',
    'all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).hex $(BUILD_DIR)/$(TARGET).bin',
    '',
    '#######################################',
    '# build the application',
    '#######################################',
    '# list of objects',
    'OBJECTS = $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))',
    'vpath %.c $(sort $(dir $(C_SOURCES)))',
    '# list of ASM program objects',
    'OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))',
    'vpath %.s $(sort $(dir $(ASM_SOURCES)))',
    '',
    '$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR)',
    '\t$(CC) -c $(CFLAGS) -Wa,-a,-ad,-alms=$(BUILD_DIR)/$(notdir $(<:.c=.lst)) $< -o $@',
    '',
    '$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR)',
    '\t$(AS) -c $(CFLAGS) $< -o $@',
    '',
    '$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) Makefile',
    '\t$(CC) $(OBJECTS) $(LDFLAGS) -o $@',
    '\t$(SZ) $@',
    '',
    '$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf | $(BUILD_DIR)',
    '\t$(HEX) $< $@',
    '',
    '$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf | $(BUILD_DIR)',
    '\t$(BIN) $< $@',
    '',
    '$(BUILD_DIR):',
    '\tmkdir $@',
    '',
    '#######################################',
    '# flash (CubeMX regen 会抹掉这两个目标,没了的话 Ctrl+M 会在烧录步报错)',
    '#######################################',
    'download_dap: all',
    '\topenocd -f openocd_dap.cfg -c "program $(BUILD_DIR)/$(TARGET).elf verify reset exit"',
    '',
    'download_jlink: all',
    '\topenocd -f openocd_jlink.cfg -c "program $(BUILD_DIR)/$(TARGET).elf verify reset exit"',
    '',
    '#######################################',
    '# clean up',
    '#######################################',
    'clean:',
    '\t-rm -fR $(BUILD_DIR)',
    '',
    '#######################################',
    '# dependencies',
    '#######################################',
    '# 自动读入 .d 依赖文件。!!! 必须放在最末尾 !!!',
    '-include $(wildcard $(BUILD_DIR)/*.d)',
    '',
    '# *** EOF ***',
    '',
]

LD_COMMENT = (
    '/* Generate a link error if heap and stack don\'t fit into RAM */\n'
    '/* 照开源工程的值:QuaternionEKF 的 kalman_filter 在 Init 时用 newlib malloc\n'
    '   分配约 27 个矩阵(6x6/6x3/3x3 的 f32),0x200 的堆会被瞬间吃穿。\n'
    '   注意:CubeMX 每次 regen 都会把这两行重置回 0x200/0x400,必须手动改回! */\n'
    '_Min_Heap_Size = 0x5000;      /* required amount of heap  */\n'
    '_Min_Stack_Size = 0x5000; /* required amount of stack */\n'
)


def fix_makefile():
    """返回 True 表示做了修改"""
    try:
        blob = open(MAKEFILE, 'rb').read()
    except OSError:
        print('[fix_regen] 找不到 Makefile,跳过')
        return False

    # 完整性检查:三个关键标记都在 = 完好,不动
    if (b'download_dap:' in blob and
            b'-larm_cortexM7lfdp_math' in blob and
            b'-include $(wildcard' in blob):
        print('[fix_regen] Makefile 完好,无需修复')
        return False

    # 找锚点:截断总是发生在 "# Generate de..." 注释处
    raw = blob.split(b'\r\n')
    anchor = None
    for i, line in enumerate(raw):
        s = line.strip()
        if s.startswith(b'# Generate de') or s == b'# Generate dependency information':
            anchor = i
            break
    if anchor is None:
        print('[fix_regen] !!! Makefile 找不到锚点且不完整,请人工检查 !!!')
        return False

    try:
        open(MAKEFILE + '.regen.bak', 'wb').write(blob)
    except OSError:
        pass

    lines = [l.decode('latin-1') for l in raw[:anchor]]
    lines += [
        '# Generate dependency information',
        'CFLAGS += -MMD -MP -MF"$(@:%.o=%.d)"',
    ]
    lines += TAIL
    open(MAKEFILE, 'wb').write(
        b'\r\n'.join(line.encode('utf-8') for line in lines))
    print('[fix_regen] Makefile 尾部已重建(%d 行),备份 Makefile.regen.bak' % len(lines))
    return True


def fix_ldscript():
    """返回 True 表示做了修改"""
    try:
        text = open(LDSCRIPT, encoding='utf-8').read()
    except OSError:
        print('[fix_regen] 找不到链接脚本,跳过')
        return False

    if '_Min_Heap_Size = 0x5000' in text:
        print('[fix_regen] 链接脚本堆栈完好,无需修复')
        return False

    if '_Min_Heap_Size = 0x200' not in text:
        print('[fix_regen] !!! 链接脚本堆栈值不认识,请人工检查 !!!')
        return False

    marker = '_Min_Heap_Size = 0x200;'
    head = text[:text.index(marker)]
    # 砍到注释行开头
    cut = head.rindex('/* Generate a link error')
    head = head[:cut]
    open(LDSCRIPT, 'w', encoding='utf-8').write(head + LD_COMMENT)
    print('[fix_regen] 链接脚本堆栈已改回 0x5000/0x5000')
    return True


if __name__ == '__main__':
    print('[fix_regen] 工程: %s' % ROOT)
    a = fix_makefile()
    b = fix_ldscript()
    if not a and not b:
        print('[fix_regen] 全部完好,收工')
