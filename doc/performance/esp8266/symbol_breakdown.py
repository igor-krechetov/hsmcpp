#!/usr/bin/env python3
"""Group the flash added by hsmcpp into categories by diffing two firmware ELF files.

Compares the symbols of a firmware built WITHOUT hsmcpp (baseline) against one built WITH it
and sums the size of every symbol that exists only in the second file, grouped by category.

Usage:
    python3 symbol_breakdown.py --nm <toolchain>/bin/xtensa-lx106-elf-nm \
        baseline/firmware.elf hsmcpp/firmware.elf

See ../footprint_esp8266.md for the results and method.
"""
import argparse
import collections
import re
import subprocess

CATEGORIES = [
    ('std::function / std::bind wrappers', r'Function_handler|std::function|_Any_data|std::_Bind'),
    ('generated HSM class + user class', r'HsmBase|BlinkHSM'),
    ('hsmcpp::Variant', r'hsmcpp::Variant'),
    ('hsmcpp dispatcher', r'HsmEventDispatcher'),
    ('hsmcpp core', r'hsmcpp::'),
    ('std::map / _Rb_tree', r'std::(map|_Rb_tree|multimap|set)'),
    ('std::list', r'std::(__cxx11::)?(list|_List)'),
    ('std::vector', r'std::(vector|_Vector)'),
    ('shared_ptr control blocks', r'shared_ptr|_Sp_|weak_ptr'),
    ('std::string', r'__cxx11::basic_string|std::string|char_traits'),
    ('C++ runtime (typeinfo, exceptions)', r'__cxa|__gxx|_Unwind|__cxxabiv1|exception|bad_'),
    ('other libstdc++', r'^(std::|__gnu)'),
]


def symbols(nm, elf):
    out = subprocess.run([nm, '-S', '--size-sort', '-C', elf], capture_output=True, text=True, check=True).stdout
    result = {}
    for line in out.splitlines():
        parts = line.split(' ', 3)
        if len(parts) == 4 and parts[2] in 'tTrRwWdD':
            result[parts[3]] = result.get(parts[3], 0) + int(parts[1], 16)
    return result


def category(name):
    for label, pattern in CATEGORIES:
        if re.search(pattern, name):
            return label
    return 'other (libc, Arduino core)'


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--nm', required=True, help='path to the toolchain nm binary')
    parser.add_argument('--top', type=int, default=20, help='number of largest new symbols to list')
    parser.add_argument('baseline_elf')
    parser.add_argument('hsmcpp_elf')
    args = parser.parse_args()

    base = symbols(args.nm, args.baseline_elf)
    with_hsm = symbols(args.nm, args.hsmcpp_elf)
    new = {name: size for name, size in with_hsm.items() if name not in base}
    grown = sum(with_hsm[n] - base[n] for n in with_hsm if n in base and with_hsm[n] > base[n])

    totals = collections.Counter()
    for name, size in new.items():
        totals[category(name)] += size
    print(f'new symbols: {sum(new.values())} bytes, growth of shared symbols: {grown} bytes')
    for label, size in totals.most_common():
        print(f'{size:7d}  {label}')
    print(f'--- {args.top} largest new symbols')
    for size, name in sorted(((s, n) for n, s in new.items()), reverse=True)[:args.top]:
        print(f'{size:7d}  {name[:140]}')


if __name__ == '__main__':
    main()
