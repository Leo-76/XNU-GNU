#!/bin/sh
# Construit le chargeur, les deux noyaux, puis build/xnu-gnu.iso (CD BIOS).
# Il faut x86_64-elf-gcc (ou gcc sous Linux, avec CROSS=) et Docker pour GRUB.
set -eu
cd "$(dirname "$0")"
for n in xnu gnu; do make -s COTE=$n ${CROSS+CROSS=$CROSS}; done
make -s chargeur ${CROSS+CROSS=$CROSS}
rm -rf build/cd && mkdir -p build/cd/boot/grub build/cd/licences
cp LICENSE unix/LICENCE-CALDERA.txt unix/Caldera-license.pdf unix/LICENCE-UNIX.txt build/cd/licences/
cp build/chargeur.elf build/cd/boot/chargeur
cp build/xnu/noyau.elf build/cd/boot/xnu
cp build/gnu/noyau.elf build/cd/boot/gnu
# GRUB ne montre rien : il charge notre chargeur et les deux noyaux en modules
cat > build/cd/boot/grub/grub.cfg <<FIN
set timeout=0
set default=0
menuentry "XNU / GNU hybride" {
    multiboot /boot/chargeur
    module /boot/xnu xnu
    module /boot/gnu gnu
    set gfxpayload=text
}
FIN
[ -n "${IMAGE-}" ] || { IMAGE=osx-noyaux-outils; docker build -q --platform linux/amd64 -t $IMAGE - < Dockerfile >/dev/null; }
docker run --rm --platform linux/amd64 -v "$PWD/build:/b" "$IMAGE" \
    grub-mkrescue -o /b/xnu-gnu.iso /b/cd >/dev/null 2>&1
ls -l build/xnu-gnu.iso
