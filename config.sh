SYSTEM_HEADER_PROJECTS="libc kernel"
PROJECTS="libc kernel"

export MAKE=${MAKE:-make}
export HOST=${HOST:-$(./default-host.sh)}

# Host gcc in 32-bit mode stands in for an i686-elf cross-compiler.
# HOST stays i686-elf so the Makefiles still pick arch/i386.
export AR=ar
export AS=as
export CC="gcc -m32"

export PREFIX=/usr
export EXEC_PREFIX=$PREFIX
export BOOTDIR=/boot
export LIBDIR=$EXEC_PREFIX/lib
export INCLUDEDIR=$PREFIX/include

# Ubuntu's gcc defaults to PIE + stack protector; neither works in a kernel.
export CFLAGS='-O2 -g -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables'
export LDFLAGS='-no-pie -Wl,--build-id=none'
# Stop host gcc's limits.h from include_next-ing a system libc limits.h that
# doesn't exist under --sysroot.
export CPPFLAGS='-D_LIBC_LIMITS_H_'

# Configure the cross-compiler to use the desired system root.
export SYSROOT="$(pwd)/sysroot"
export CC="$CC --sysroot=\"$SYSROOT\""

# Work around that the -elf gcc targets doesn't have a system include directory
# because it was configured with --without-headers rather than --with-sysroot.
if echo "$HOST" | grep -Eq -- '-elf($|-)'; then
  export CC="$CC -isystem=$INCLUDEDIR"
fi
