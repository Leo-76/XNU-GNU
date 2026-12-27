# make COTE=gnu|xnu construit un noyau ; make iso construit tout le CD (voir construire.sh)
CROSS ?= x86_64-elf-
CC = $(CROSS)gcc
LD = $(CROSS)ld
OBJCOPY = $(CROSS)objcopy
COTE ?= xnu
B = build/$(COTE)
COMMUN = -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -mno-red-zone -fno-asynchronous-unwind-tables -fcf-protection=none -fno-tree-loop-distribute-patterns -Wall -Wextra -Wno-unused-parameter -Icommun/include
KFLAGS = $(COMMUN) -mgeneral-regs-only -mcmodel=kernel -Icommun/noyau -I$(COTE)/noyau -I$(COTE)/lib
UFLAGS = $(COMMUN) -mcmodel=small -ffunction-sections -Icommun/lib -I$(COTE)/lib -Icommun/sh -I$(COTE)/cmd

ENTETES = commun/include/abi.h commun/noyau/k.h commun/noyau/claviers.h commun/lib/libc.h commun/sh/sh.h $(wildcard $(COTE)/lib/*.h $(COTE)/noyau/*.h $(COTE)/cmd/*.h)
KSRC = $(wildcard commun/noyau/*.c commun/noyau/*.S $(COTE)/noyau/*.c)
# boot.o en premier : il porte l'entete Multiboot
KOBJ = $(B)/k/boot.o $(filter-out $(B)/k/boot.o,$(addprefix $(B)/k/,$(addsuffix .o,$(notdir $(basename $(KSRC))))))
LSRC = $(wildcard commun/lib/*.c commun/lib/sys/*.c $(COTE)/lib/*.c)
LOBJ = $(addprefix $(B)/l/,$(addsuffix .o,$(notdir $(basename $(LSRC))))) $(B)/l/crt0.o $(B)/l/retour.o
SHOBJ = $(patsubst commun/sh/%.c,$(B)/sh/%.o,$(wildcard commun/sh/*.c))
CMDS = $(sort $(notdir $(basename $(wildcard commun/cmd/*.c $(COTE)/cmd/*.c))))
BINS = $(addprefix $(B)/bin/,sh $(CMDS))

all: $(B)/noyau.elf

vpath %.c commun/noyau $(COTE)/noyau
$(B)/k/%.o: %.c $(ENTETES) | $(B)/k
	$(CC) $(KFLAGS) -c $< -o $@
$(B)/k/%.o: commun/noyau/%.S | $(B)/k
	$(CC) -c $< -o $@

define regle
$(B)/$(1)/%.o: $(2)/%.c $(ENTETES) | $(B)/$(1)
	$$(CC) $$(UFLAGS) -c $$< -o $$@
endef
$(eval $(call regle,l,commun/lib))
$(eval $(call regle,l,commun/lib/sys))
$(eval $(call regle,l,$(COTE)/lib))
$(eval $(call regle,sh,commun/sh))
$(eval $(call regle,c,commun/cmd))
$(eval $(call regle,c,$(COTE)/cmd))
$(B)/l/crt0.o: commun/lib/crt0.S | $(B)/l
	$(CC) -c $< -o $@
$(B)/l/retour.o: $(COTE)/lib/retour.S | $(B)/l
	$(CC) -c $< -o $@

LIER = $(LD) -static -s --gc-sections -z max-page-size=0x1000 -T commun/lib/user.ld -o $@ $(filter %.o,$^)
$(B)/bin/sh: $(SHOBJ) $(LOBJ) commun/lib/user.ld | $(B)/bin
	$(LIER)
$(B)/bin/%: $(B)/c/%.o $(LOBJ) commun/lib/user.ld | $(B)/bin
	$(LIER)

# les programmes sont incorpores au noyau, qui les installe dans /bin au demarrage
$(B)/k/binaires.o: $(BINS) | $(B)/k
	{ echo '.section .rodata'; for p in sh $(CMDS); do printf '.balign 16\nd_%s: .incbin "$(B)/bin/%s"\nf_%s:\nn_%s: .asciz "%s"\n' $$p $$p $$p $$p $$p; done; \
	  printf '.balign 8\n.global binaires\nbinaires:\n'; for p in sh $(CMDS); do echo ".quad n_$$p, d_$$p, f_$$p"; done; echo '.quad 0, 0, 0'; } > $(B)/k/binaires.S
	$(CC) -c $(B)/k/binaires.S -o $@

$(B)/noyau64.elf: $(KOBJ) $(B)/k/binaires.o commun/noyau/linker.ld
	$(LD) -z max-page-size=0x1000 -T commun/noyau/linker.ld -o $@ $(KOBJ) $(B)/k/binaires.o
# Multiboot 1 exige une enveloppe ELF 32 bits
$(B)/noyau.elf: $(B)/noyau64.elf
	$(OBJCOPY) -O elf32-i386 $< $@

$(B)/k $(B)/l $(B)/sh $(B)/c $(B)/bin:
	mkdir -p $@

iso:
	sh construire.sh
clean:
	rm -rf build
.PHONY: all iso clean
.SECONDARY:

# le chargeur a menu (32 bits)
CHFLAGS = -m32 -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -mgeneral-regs-only -fno-asynchronous-unwind-tables -fcf-protection=none -fno-tree-loop-distribute-patterns -finput-charset=UTF-8 -Wall -Wextra
CHOBJ = build/chargeur/entree.o $(patsubst chargeur/%.c,build/chargeur/%.o,$(wildcard chargeur/*.c))
chargeur: build/chargeur.elf
build/chargeur/%.o: chargeur/%.c chargeur/chargeur.h | build/chargeur
	$(CC) $(CHFLAGS) -c $< -o $@
build/chargeur/entree.o: chargeur/entree.S | build/chargeur
	$(CC) -m32 -c $< -o $@
build/chargeur.elf: $(CHOBJ) chargeur/lien.ld
	$(LD) -m elf_i386 -z max-page-size=0x1000 -T chargeur/lien.ld -o $@ $(CHOBJ)
build/chargeur:
	mkdir -p $@
.PHONY: chargeur
