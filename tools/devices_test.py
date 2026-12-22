#!/usr/bin/env python3
"""Check the Moscow /dev character devices on two QEMU CPU configurations."""
import argparse
from pathlib import Path
import shutil
import tempfile

from qemu_test import IMAGE, Machine, clean


def check_devices(qemu, image, port, hardware):
    cpu = "max,+rdrand" if hardware else "max,-rdseed,-rdrand"
    machine = Machine(qemu, [(str(image), "raw")], port, [],
                      extra=["-cpu", cpu], memory=1024)
    try:
        machine.serial.output_to_prompt(timeout=60)

        def check(command, expected):
            output = []
            for line in command.splitlines():
                machine.serial.command(line)
                output.append(clean(machine.serial.output_to_prompt(timeout=60)))
            actual = "\n".join(part for part in output if part)
            assert actual == expected, (cpu, command, expected, actual)

        check('ls(_): "/dev"', "null\nzero\nentropy\nprng\nhda")
        check('is_dir(d): "/dev"\nprint(_): d', "1")
        check('file_exists(e): "//dev/./zero"\nprint(_): e', "true")
        check('open_file(h): "/dev/null" "r+b"', "")
        check('read_file(v): h\nlen(n): v\nprint(_): n', "0")
        check('write_file(n): h "discard"\nprint(_): n', "7")
        check('close_file(s): h\nprint(_): s', "0")
        check('read_bytes(v): "/dev/zero" 4\nprint(_): v', "[0,0,0,0]")
        check('open_file(h): "/dev/zero" "rb"', "")
        check('read_file(v): h\nprint(_): {v = null}', "true")
        check('read_file(v): h 65537\nlen(n): v\nprint(_): n', "65536")
        check('write_file(n): h "x"\nprint(_): n', "-1")
        check('close_file(_): h', "")
        check('text_bytes(v): "abc"\nwrite_bytes(n): "/dev/zero" v\nprint(_): n', "3")
        check('remove_file(n): "/dev/null"\nprint(_): n', "-1")
        check('open_file(h): "/dev/prng" "wb"\nprint(_): h', "-1")
        check('writefile(s): "/dev/entropy" "seed"\nprint(_): s', "-1")
        check('read_bytes(v): "/dev/entropy" 32\nlen(n): v\nprint(_): n', "32")
        check('open_file(h): "/dev/entropy" "rb"\nread_file(v): h\nlen(n): v\nprint(_): n', "224")
        check('read_file(v): h 8\nlen(n): v\nprint(_): n', "0")
        check('close_file(_): h', "")
        check('open_file(h): "/dev/prng" "rb"', "")
        check('read_file(a): h 7\nread_file(b): h 9\nlen(n): a\n'
              'len(m): b\nprint(_): {n = 7 && m = 9}', "true")
        check('read_file(a): h 32\nread_file(b): h 32\nlen(n): a\n'
              'len(m): b\nprint(_): {n = 32 && m = 32 && a != b}', "true")
        check('close_file(_): h', "")
    finally:
        machine.close()
        machine.proc.wait(timeout=10)
    print(f"PASS Moscow character devices with {cpu}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default="qemu-system-x86_64")
    parser.add_argument("--port", type=int, default=6244)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        image = Path(directory) / "mdev.img"
        shutil.copyfile(IMAGE, image)
        check_devices(args.qemu, image, args.port, True)
        check_devices(args.qemu, image, args.port + 1, False)


if __name__ == "__main__":
    main()
