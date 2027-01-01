#!/usr/bin/env bash
# Run from the source root. Build only in disposable copies.
set -eu
# Each test uses its own Make invocation and private build tree.
unset MAKEFLAGS MFLAGS MAKELEVEL ADHDOS_CMDLINE LOG REVEAL MODE
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

build() {
    mkdir "$work/$1"
    tar -cf - Makefile config.mk kernel libc user | tar -xf - -C "$work/$1"
    (
        cd "$work/$1"
        if [[ $1 == faults ]]; then
            cp "$OLDPWD/tests/faults.c" user/adhsh.c
        fi
        make -j8 "$2" >build.log 2>&1 || { tail -15 build.log; exit 1; }
        grep 'warning:' build.log || true
    )
}

keys() {
    for key in "$@"; do
        echo "sendkey $key 25"
        sleep .07
    done
}

boot() (
    cd "$work/$1"
    ram=$2
    image=build/adhDOS-selftest.iso
    if [[ $1 == shell ]]; then image=build/adhDOS.iso; fi
    (
        sleep 3
        if [[ $1 == shell ]]; then
            keys c l e a r ret p s ret m e m ret u p t i m e ret s y s i n f o ret
            keys e c h o spc a ret up ret e c h o spc b up down ret
            sleep .3
            echo "pmemsave 0xb8000 7200 \"$ram.bin\""
            sleep .3
        else
            marker='adhSH.*SLEEP'
            if [[ $1 == faults ]]; then
                for attempt in {1..120}; do
                    grep -q 'adhSH.*SLEEP' "$ram.log" && break
                    sleep .1
                done
                keys ret
                marker='Reaper: Killing Task (5)'
            fi
            for attempt in {1..120}; do
                grep -q "$marker" "$ram.log" && break
                sleep .1
            done
            sleep .6
        fi
        echo quit
    ) | timeout 20 qemu-system-i386 -display none -nic none -no-reboot \
        -m "$ram" -cdrom "$image" -serial file:"$ram.log" -monitor stdio >/dev/null
    if [[ $1 == shell ]]; then
        python3 - "$ram.bin" <<'PY'
import re, sys
data = open(sys.argv[1], 'rb').read()[::2]
screen = '\n'.join(data[i:i+80].decode('ascii','replace').rstrip()
                   for i in range(0,len(data),80)).strip()
print(screen)
assert 'reaper' in screen and re.search(r'user +RUN +\d+ +adhSH', screen)
assert screen.count('KiB free') == 2 and 'Arch      i386' in screen
assert len(re.findall(r'Uptime +0h 0m [1-9]\d*s', screen)) == 2
assert screen.count('adhSH> echo a\na\n') == 2
assert screen.endswith('adhSH> echo b\nb\nadhSH>')
PY
    else
        grep -q 'Monitor Check 3' "$ram.log" || { tail -12 "$ram.log"; exit 1; }
        grep -q 'Private mappings: PASS' "$ram.log"
        grep -q '1000 create/exit/reap cycles: PASS' "$ram.log"
        if [[ $1 == faults ]]; then
            grep -q '(adhSH) exiting with code 142' "$ram.log" || { tail -60 "$ram.log"; exit 1; }
            grep -q 'Reaper: Killing Task (5)' "$ram.log"
            awk '/Reaper: Killing Task \(5\)/ {reaped=1}
                 reaped && /adhSH.*SLEEP/ {ok=1}
                 END {exit !ok}' "$ram.log"
        else
            grep -q 'adhSH.*SLEEP' "$ram.log"
        fi
    fi
    echo "$1 $ram MiB PASS"
)

build shell release
build selftest selftest
build faults selftest
build debug debug
cp tests/session.py "$work/"
pids=()
for ram in 128 256 512; do
    boot shell "$ram" &
    pids+=($!)
    boot selftest "$ram" &
    pids+=($!)
done
boot faults 256 &
pids+=($!)
status=0
for pid in "${pids[@]}"; do wait "$pid" || status=1; done
(cd "$work/debug" && python3 ../session.py debug) || status=1
(cd "$work/shell" && python3 ../session.py shell) || status=1
# Exercise incremental rebuilds in the same directory, including spaces.
build "build modes" selftest
(
    cd "$work/build modes"
    make -j8 debug LOG=debug REVEAL=off >debug.log 2>&1 || { tail debug.log; exit 1; }
    python3 ../session.py assert
    make -j8 release ADHDOS_CMDLINE=quiet >release.log 2>&1 || { tail release.log; exit 1; }
    cmp build/release/user/adhSH.bin ../shell/build/release/user/adhSH.bin
    {
        # DWARF records the build directory. Compare loadable bytes only.
        objcopy -O binary build/release/kernel/adhDOS.kernel release.bin
        objcopy -O binary ../shell/build/release/kernel/adhDOS.kernel clean.bin
        cmp release.bin clean.bin
    }
    python3 ../session.py quiet
    # Switching boot options must regenerate GRUB without recompiling the kernel.
    touch reference
    make -j8 iso REVEAL=off >iso.log 2>&1
    grep -q 'log=info reveal=off' build/release/isodir/boot/grub/grub.cfg
    test ! build/release/kernel/adhDOS.kernel -nt reference
    test -f build/adhDOS-debug.iso && test -f build/adhDOS-selftest.iso
    touch adhDOS-vTEST.iso
    make clean
    test ! -e build
    test -f adhDOS-vTEST.iso
    make -j8 build >compile.log 2>&1
    test -s build/release/sysroot/boot/adhDOS.kernel
    test ! -e build/adhDOS.iso
    make -j8 rebuild >rebuild.log 2>&1
    test -s build/adhDOS.iso
    echo 'Make profiles, incremental ISO, clean and rebuild PASS'
)
exit "$status"
