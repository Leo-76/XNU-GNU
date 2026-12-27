# Outils de construction du CD (GCC, GRUB BIOS, xorriso)
FROM --platform=linux/amd64 debian:13
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc libc6-dev binutils grub-common grub-pc-bin xorriso mtools make
