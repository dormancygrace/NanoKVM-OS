#!/usr/bin/env python3
"""Play the starts of a Pro between its eMMC and a card (rootfs/nkos-boot-from.c).

  test-boot-from.py

The two tools and U-Boot's start_card_if_asked() run as they are, on a file in
place of the registers. The first stage's choice of a slot is played here, and
so are the partitions. Needs g++.
"""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parents[1]
BACKUP0, MODE, IS_SD = 0x02390024, 0x0239000c, 0x714
A, B, A_OK, B_OK, TRYING_B, START_CARD = (1 << n for n in (2, 3, 4, 5, 26, 28))
MAGIC = (0x55543322).to_bytes(4, 'little')
# A register whose neighbours set and clear its bits. The boot mode takes writes only where the test says so.
REGISTER = r'''
#include <cstdint>
#include <sys/stat.h>
struct Register {
	uint32_t v;
	operator uint32_t() const { return v; }
	Register &operator=(uint32_t x) {
		struct stat s;
		Register *page = (Register *)((uintptr_t)this & ~0xffful);
		switch ((uintptr_t)this & 0xfff) {
		case 0x28: page[0x24 / 4].v |= x; break;
		case 0x2c: page[0x24 / 4].v &= ~x; break;
		case 0x10: if (!stat(ROOT "/takes-mode", &s)) page[0x0c / 4].v |= x; break;
		case 0x14: if (!stat(ROOT "/takes-mode", &s)) page[0x0c / 4].v &= ~x; break;
		default: v = x;
		}
		return *this;
	}
};
'''
UBOOT = r'''
#include <cstdio>
#include <fcntl.h>
#include <sys/mman.h>
typedef uint32_t u32;
#define BIT(n) (1u << (n))
static char *memory;
static u32 readl(u32 a) { return *(u32 *)(memory + a); }
static unsigned char readb(u32 a) { return *(unsigned char *)(memory + a); }
static void writeb(unsigned char v, u32 a) { *(memory + a) = (char)v; }
static void writel(u32 v, u32 a) { *(Register *)(memory + a) = v; }
%s
int main()
{
	memory = (char *)mmap(NULL, 0x02391000, PROT_READ | PROT_WRITE, MAP_SHARED, open(ROOT "/dev/mem", O_RDWR), 0);
	start_card_if_asked();
	return booted_from_card() ? 10 : 0;
}
'''


def added(number, start, end):
    """What a patch of U-Boot adds from one line up to another."""
    patch, = (HERE / 'uboot').glob(number + '-*')
    text = '\n'.join(line[1:] for line in patch.read_text().splitlines() if line.startswith('+'))
    return text[text.index(start):text.index(end)]


class Device:
    def __init__(self, root):
        self.root = root
        for name in 'dev', 'run', 'media/stock/nkos', 'proc/device-tree/chosen':
            (root / name).mkdir(parents=True)
        define = f'-DROOT="{root}"'
        base = ['g++', '-fpermissive', '-w', define, '-include', str(root / 'register.h')]
        (root / 'register.h').write_text(REGISTER)
        for tool in 'nkos-boot-from', 'nkos-boot-ok':
            text = (HERE / f'rootfs/{tool}.c').read_text()
            (root / f'{tool}.cpp').write_text(re.sub(r'volatile uint32_t\b', 'Register', text))
            subprocess.run([*base, root / f'{tool}.cpp', '-o', root / tool], check=True)
        first = added('0031', '#define BOOT_MODE_INFO', '\tenv_set("mmcdev"')
        second = added('0032', '#define BACKUP0_TRYING_B', '\tstart_card_if_asked();')
        (root / 'uboot.cpp').write_text(UBOOT % (
            '#define CHIPMODE_BACKUP0 0x02390024\n#define BACKUP0_SLOT_B BIT(3)\n' + first + second))
        subprocess.run([*base, root / 'uboot.cpp', '-o', root / 'uboot'], check=True)

    def reset(self, takes_mode=False, button=False):
        with open(self.root / 'dev/mem', 'wb') as f:
            f.truncate(0x02391000)
        for name in 'run/nkos-boot-from-emmc', 'takes-mode', 'media/stock/nkos/update-state':
            (self.root / name).unlink(missing_ok=True)
        if takes_mode:
            (self.root / 'takes-mode').touch()
        (self.root / 'media/stock/nkos/carrier').touch()
        (self.root / 'proc/device-tree/chosen/nanokvm,start-from-card').touch()
        for number in 3, 4, 5, 6, 10, 11:
            (self.root / f'dev/mmcblk0p{number}').write_bytes({3: b'atf', 4: b'atf', 5: b'uboot', 6: b'uboot'}.get(number, b'optee') * 50000)
        for name in 'mmcblk0', 'mmcblk1':
            disk = bytearray(0xae00 * 512 + 512)
            disk[440:445], disk[510:512], disk[4:8] = b'NKOS\1', b'\x55\xaa', MAGIC
            for offset in 1792 * 1024, 3328 * 1024, 0x9e00 * 512, 0xae00 * 512:
                disk[offset + 4:offset + 8] = MAGIC
            (self.root / 'dev' / name).write_bytes(disk)
        self.card_answers = True
        self.power(button)

    def word(self, at, value=None):
        with open(self.root / 'dev/mem', 'r+b') as f:
            f.seek(at)
            if value is None:
                return int.from_bytes(f.read(4), 'little')
            f.write(value.to_bytes(4, 'little'))

    def power(self, button=False):
        self.word(BACKUP0, 0)
        self.word(MODE, 0 if button else 1)
        return self.start()

    def start(self):
        """A reset: the boot ROM, the first stage (select_slot_ab() of the SDK) and U-Boot. What starts, and its slot."""
        for _ in range(9):
            state = self.word(BACKUP0)
            if not state & (A | B):
                slot, state = A, state & ~(A_OK | B_OK)
            elif state & A:
                slot, state = A if state & A_OK else B, state & ~A_OK
            else:
                slot, state = B if state & B_OK else A, state & ~B_OK
            self.word(BACKUP0, state & ~(A | B) | slot)
            self.word(0x700, 0x12345678)
            self.word(IS_SD, 0 if self.word(MODE) & 0xf else 1)
            side = 'card' if subprocess.run([self.root / 'uboot'], stdout=subprocess.DEVNULL).returncode == 10 else 'emmc'
            if side == 'card' and not self.card_answers:
                continue  # U-Boot cannot read it and resets
            (self.root / 'run/nkos-boot-from-emmc').unlink(missing_ok=True)
            return side + ' ' + 'AB'[slot == B]
        raise AssertionError('it resets for ever')

    def tool(self, name, *args):
        return subprocess.run([self.root / name, *args], capture_output=True, text=True)

    def confirm(self):
        assert self.tool('nkos-boot-ok').returncode == 0

    def choose(self, side, status=0):
        result = self.tool('nkos-boot-from', side)
        assert result.returncode == status, (side, result)

    def restart(self):
        assert self.tool('nkos-boot-from', '--keep').returncode == 0
        return self.start()


def test(d):
    # There, once more, and back.
    d.reset()
    d.confirm()
    assert d.restart() == 'emmc A'
    d.confirm()
    d.choose('card')
    assert d.restart() == 'card A' and d.tool('nkos-boot-from').stdout == 'card\n'
    assert d.tool('nkos-boot-from', '--by-uboot').returncode == 0
    d.confirm()
    for _ in range(3):
        assert d.restart() == 'card A'
        d.confirm()
    d.choose('emmc')
    d.choose('card')
    assert d.restart() == 'card A'
    d.confirm()
    d.choose('emmc')
    assert d.restart() == 'emmc A' and d.tool('nkos-boot-from').stdout == 'emmc\n'
    assert d.tool('nkos-boot-from', '--by-uboot').returncode == 1
    d.confirm()
    assert d.restart() == 'emmc A'

    # Whatever goes wrong with the card ends in the eMMC, and so does a power cut.
    for confirmed in False, True:
        d.reset()
        d.confirm()
        d.choose('card')
        assert d.start() == 'card A'
        if confirmed:
            d.confirm()
        assert d.start().startswith('emmc')  # a crash: no clean shutdown
    d.reset()
    d.choose('card')
    d.card_answers = False
    assert d.start().startswith('emmc')
    d.reset()
    d.choose('card')
    assert d.power() == 'emmc A'
    d.choose('card')
    d.choose('emmc')
    assert d.restart().startswith('emmc')

    # An update of the card's system: it works, or it hangs and slot A of the card takes over.
    for works in True, False:
        d.reset()
        d.confirm()
        d.choose('card')
        d.start()
        d.confirm()
        assert d.tool('nkos-boot-ok', '--try-b').returncode == 0
        assert d.restart() == 'card B'
        if works:
            d.confirm()  # and a crash before --end is one that ends in the eMMC
            assert not d.word(BACKUP0) & START_CARD
            d.tool('nkos-boot-ok', '--end')
            assert d.restart() == 'card B'
            d.confirm()
            assert d.start().startswith('emmc')  # a crash later on
        else:
            assert d.start() == 'card A' and d.tool('nkos-boot-ok', '--tried').returncode == 0
            d.confirm()
            d.tool('nkos-boot-ok', '--end')
            assert d.restart() == 'card A'
            assert d.start().startswith('emmc')
    # Dead in both slots
    d.reset()
    d.choose('card')
    d.start()
    d.tool('nkos-boot-ok', '--try-b')
    assert d.restart() == 'card B' and d.start() == 'card A' and d.start().startswith('emmc')

    # An update of the eMMC that is staged after the choice comes first.
    d.reset()
    d.confirm()
    d.choose('card')
    d.tool('nkos-boot-ok', '--try-b')
    assert d.restart() == 'emmc B'

    # What it refuses, without a change.
    def old_card(root):
        with open(root / 'dev/mmcblk1', 'r+b') as f:
            f.seek(444)
            f.write(b'\0')

    def late_difference(root):
        with open(root / 'dev/mmcblk0p4', 'r+b') as f:
            f.seek(-1, 2)
            f.write(b'x')

    for status, spoil in (
        (1, lambda root: (root / 'media/stock/nkos/update-state').touch()),
        (1, late_difference),
        (1, lambda root: (root / 'dev/mmcblk0p11').unlink()),
        (1, lambda root: (root / 'dev/mmcblk1').write_bytes(bytes(1 << 20))),
        (1, old_card),
        (3, lambda root: (root / 'proc/device-tree/chosen/nanokvm,start-from-card').unlink()),
        (3, lambda root: (root / 'media/stock/nkos/carrier').unlink()),
    ):
        d.reset()
        d.confirm()
        before = d.word(BACKUP0)
        spoil(d.root)
        d.choose('card', status)
        assert d.word(BACKUP0) == before

    # Back without a look at the eMMC, whose loader started this.
    d.reset()
    d.choose('card')
    d.start()
    (d.root / 'dev/mmcblk1').unlink()
    d.choose('emmc')
    assert d.restart() == 'emmc A'

    # Started with the button.
    d.reset(button=True)
    assert d.tool('nkos-boot-from').stdout == 'card\n' and d.tool('nkos-boot-from', '--by-uboot').returncode == 1
    d.choose('emmc', 3)
    assert d.restart() == 'card B'  # not confirmed
    d.reset(takes_mode=True, button=True)
    d.confirm()
    d.choose('emmc')
    assert d.restart() == 'emmc A'


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        test(Device(Path(directory)))
    print('ok')
