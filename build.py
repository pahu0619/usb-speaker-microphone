from pathlib import Path
import argparse
import json
import struct
import shutil
import subprocess

parser = argparse.ArgumentParser(description='Build RadioMic firmware')
parser.add_argument('--toolchain', type=Path, required=True)
parser.add_argument('--check', action='store_true')
parser.add_argument('--vid', type=lambda value: int(value, 0))
parser.add_argument('--pid', type=lambda value: int(value, 0))
args = parser.parse_args()
if args.check:
    if args.vid is not None or args.pid is not None:
        parser.error('Use --check or --vid/--pid')
    vid = pid = 0xFFFF
else:
    if args.vid is None or args.pid is None:
        parser.error('Specify --vid and --pid, or --check')
    if not 0 < args.vid <= 0xFFFF or not 0 <= args.pid <= 0xFFFF:
        parser.error('VID/PID range: 0x0000 to 0xFFFF; VID must be nonzero')
    vid, pid = args.vid, args.pid

root = Path(__file__).resolve().parent
firmware = root / 'firmware'
build = root / 'build'
build.mkdir(exist_ok=True)
toolchain = args.toolchain.resolve()

def run(tool, *arguments):
    executable = toolchain / ('arm-none-eabi-' + tool + '.exe')
    return subprocess.check_output([str(executable), *map(str, arguments)], cwd=build, text=True, encoding='utf-8', errors='replace')

third_party = firmware / 'third_party'
tinyusb = third_party / 'tinyusb/src'
cmsis = third_party / 'cmsis-device-f4'
includes = [firmware/'include', tinyusb, cmsis/'Include', third_party/'CMSIS_5/CMSIS/Core/Include']
flags = ['-mcpu=cortex-m4', '-mthumb', '-std=c11', '-Os', '-ffreestanding', '-fno-builtin', '-ffunction-sections', '-fdata-sections', '-Wall', '-Wextra', '-Werror', '-DSTM32F411xE', '-DHSE_VALUE=8000000', '-DRADIOMIC_RELEASE_CANDIDATE=1', '-DRADIOMIC_EXPERIMENTAL_AUDIO=0', '-DRADIOMIC_PRIVATE_TEST=0', f'-DRADIOMIC_USB_VID={vid}', f'-DRADIOMIC_USB_PID={pid}', *('-I'+str(path) for path in includes)]
sources = [*sorted((firmware/'src').glob('*.c')), cmsis/'Source/Templates/system_stm32f4xx.c', cmsis/'Source/Templates/gcc/startup_stm32f411xe.s', *(tinyusb/path for path in ['tusb.c', 'common/tusb_fifo.c', 'device/usbd.c', 'class/audio/audio_device.c', 'class/hid/hid_device.c', 'portable/synopsys/dwc2/dwc2_common.c', 'portable/synopsys/dwc2/dcd_dwc2.c'])]
objects = []
for index, source in enumerate(sources):
    obj = build / f'{index:02d}-{source.stem}.o'
    run('gcc', *flags, '-c', source, '-o', obj)
    objects.append(obj)
libgcc = run('gcc', '-mcpu=cortex-m4', '-mthumb', '-print-libgcc-file-name').strip()
elf = build / 'RadioMic.elf'
shutil.copyfile(libgcc, build/'libgcc.a')
shutil.copyfile(firmware/'stm32f411.ld', build/'link.ld')
run('ld', '--gc-sections', '-T', 'link.ld', '-Map=RadioMic.map', *(obj.name for obj in objects), 'libgcc.a', '-o', elf.name)
run('objcopy', '--dump-section', '.isr_vector='+str(build/'vectors.dat'), elf)
vectors = (build/'vectors.dat').read_bytes()
symbols = {}
for line in run('nm', elf).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
if struct.unpack_from('<I', vectors)[0] != 0x20020000:
    raise RuntimeError('Initial stack pointer mismatch')
handlers = {1:'Reset_Handler', 2:'NMI_Handler', 3:'HardFault_Handler', 4:'MemManage_Handler', 5:'BusFault_Handler', 6:'UsageFault_Handler', 15:'SysTick_Handler', 30:'DMA1_Stream3_IRQHandler', 31:'DMA1_Stream4_IRQHandler', 52:'SPI2_IRQHandler', 83:'OTG_FS_IRQHandler'}
for index, name in handlers.items():
    value = struct.unpack_from('<I', vectors, index*4)[0]
    if not value & 1 or value & ~1 != symbols[name] & ~1:
        raise RuntimeError('Vector mismatch: '+name)
run('objcopy', '--dump-section', '.data='+str(build/'data.dat'), elf)
data = (build/'data.dat').read_bytes()
offset = symbols['device'] - symbols['_sdata']
if struct.unpack_from('<HH', data, offset+8) != (vid, pid):
    raise RuntimeError('USB identity mismatch')
if struct.unpack_from('<H', data, offset+12)[0] != 0x0100:
    raise RuntimeError('Firmware identity mismatch')
if not args.check:
    run('objcopy', '-O', 'ihex', elf, build/'RadioMic.hex')
    run('objcopy', '-O', 'binary', elf, build/'RadioMic.bin')
    image = (build/'RadioMic.bin').read_bytes()
    if image[:8] != vectors[:8] or len(image) > 512*1024:
        raise RuntimeError('Flash image mismatch')
result = dict(result='PASS', sources=len(sources), vid=f'{vid:04X}', pid=f'{pid:04X}', mode='check' if args.check else 'image', size=run('size', elf).strip())
(build/'result.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
print(json.dumps(result, indent=2))
