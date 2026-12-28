# make COTE=gnu|xnu construit un noyau ; make iso construit tout le CD (voir construire.sh)
CROSS ?= x86_64-elf-
CC = $(CROSS)gcc
LD = $(CROSS)ld
OBJCOPY = $(CROSS)objcopy
COTE ?= xnu
B = build/$(COTE)
S = sys/compat/$(COTE)
L = lib/libc/$(COTE)
COMMUN = -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -mno-red-zone -fno-asynchronous-unwind-tables -fcf-protection=none -fno-tree-loop-distribute-patterns -Wall -Wextra -Wno-unused-parameter -Iinclude -I$(L)
KFLAGS = $(COMMUN) -mgeneral-regs-only -mcmodel=kernel -Isys/sys -Isys/dev -I$(S)
UFLAGS = $(COMMUN) -mcmodel=small -ffunction-sections -Ibin/sh

ENTETES = $(wildcard include/*.h $(L)/*.h $(S)/*.h sys/sys/*.h sys/dev/*.h bin/sh/*.h usr.bin/pdp11/*.h)
KDIRS = sys/kern sys/vm sys/fs sys/dev $(S)
KSRC = $(wildcard $(addsuffix /*.c,$(KDIRS)) sys/amd64/*.S)
# boot.o en premier : il porte l'entete Multiboot
KOBJ = $(B)/k/boot.o $(filter-out $(B)/k/boot.o,$(addprefix $(B)/k/,$(addsuffix .o,$(notdir $(basename $(KSRC))))))
LDIRS = lib/libc/gen lib/libc/stdio lib/libc/sys $(L)
LSRC = $(wildcard $(addsuffix /*.c,$(LDIRS)))
LOBJ = $(addprefix $(B)/l/,$(addsuffix .o,$(notdir $(basename $(LSRC))))) $(B)/l/crt0.o $(B)/l/retour.o
SHOBJ = $(patsubst bin/sh/%.c,$(B)/sh/%.o,$(wildcard bin/sh/*.c))
# une commande par dossier : <dossier>/<nom>/<nom>.c, ou <nom>/<cote>/<nom>.c si les cotes different
CSRC = $(filter-out bin/sh/% usr.bin/pdp11/%,$(foreach d,bin sbin usr.bin tests,$(wildcard $(d)/*/*.c $(d)/*/$(COTE)/*.c)))
CMDS = $(sort $(notdir $(basename $(CSRC))))
BINS = $(addprefix $(B)/bin/,sh pdp11 $(CMDS))
PDP = usr.bin/pdp11
LDU = lib/libc/csu/user.ld
LDK = sys/amd64/linker.ld

all: $(B)/noyau.elf

vpath %.c $(KDIRS)
$(B)/k/%.o: %.c $(ENTETES) | $(B)/k
	$(CC) $(KFLAGS) -c $< -o $@
$(B)/k/%.o: sys/amd64/%.S | $(B)/k
	$(CC) -c $< -o $@

define regle
$(B)/$(1)/%.o: $(2)/%.c $(ENTETES) | $(B)/$(1)
	$$(CC) $$(UFLAGS) -c $$< -o $$@
endef
$(foreach d,$(LDIRS),$(eval $(call regle,l,$(d))))
$(eval $(call regle,sh,bin/sh))
$(eval $(call regle,pdp,$(PDP)))
define regle_cmd
$(B)/c/$(basename $(notdir $(1))).o: $(1) $(ENTETES) | $(B)/c
	$$(CC) $$(UFLAGS) -c $$< -o $$@
endef
$(foreach f,$(CSRC),$(eval $(call regle_cmd,$(f))))
$(B)/l/crt0.o: lib/libc/csu/crt0.S | $(B)/l
	$(CC) -c $< -o $@
$(B)/l/retour.o: $(L)/retour.S | $(B)/l
	$(CC) -c $< -o $@

LIER = $(LD) -static -s --gc-sections -z max-page-size=0x1000 -T $(LDU) -o $@ $(filter %.o,$^)
$(B)/bin/sh: $(SHOBJ) $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)
$(B)/bin/pdp11: $(patsubst $(PDP)/%.c,$(B)/pdp/%.o,$(wildcard $(PDP)/*.c)) $(B)/l/setjmp.o $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)
$(B)/l/setjmp.o: lib/libc/gen/setjmp.S | $(B)/l
	$(CC) -c $< -o $@
$(B)/bin/%: $(B)/c/%.o $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)

# les programmes sont incorpores au noyau, qui les installe dans /bin au demarrage
# le disque V6 prepare (voir tools/preparer.py), incorpore au noyau
build/rk0: share/v6/v6-gnu-xnu.rk.gz
	mkdir -p build && gzip -dc $< > $@
$(B)/k/binaires.o: $(BINS) build/rk0 | $(B)/k
	{ echo '.section .rodata'; for p in sh pdp11 $(CMDS); do printf '.balign 16\nd_%s: .incbin "$(B)/bin/%s"\nf_%s:\nn_%s: .asciz "%s"\n' $$p $$p $$p $$p $$p; done; \
	  printf '.balign 8\n.global binaires\nbinaires:\n'; for p in sh pdp11 $(CMDS); do echo ".quad n_$$p, d_$$p, f_$$p"; done; echo '.quad 0, 0, 0'; printf '.balign 16\n.global disque_v6, disque_v6_fin\ndisque_v6: .incbin "build/rk0"\ndisque_v6_fin:\n'; } > $(B)/k/binaires.S
	$(CC) -c $(B)/k/binaires.S -o $@

$(B)/noyau64.elf: $(KOBJ) $(B)/k/binaires.o $(LDK)
	$(LD) -z max-page-size=0x1000 -T $(LDK) -o $@ $(KOBJ) $(B)/k/binaires.o
# Multiboot 1 exige une enveloppe ELF 32 bits
$(B)/noyau.elf: $(B)/noyau64.elf
	$(OBJCOPY) -O elf32-i386 $< $@

$(B)/k $(B)/l $(B)/sh $(B)/pdp $(B)/c $(B)/bin:
	mkdir -p $@

iso:
	sh release/construire.sh
clean:
	rm -rf build
.PHONY: all iso clean
.SECONDARY:

# le chargeur a menu (32 bits)
BOOT = stand
CHFLAGS = -m32 -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -mgeneral-regs-only -fno-asynchronous-unwind-tables -fcf-protection=none -fno-tree-loop-distribute-patterns -finput-charset=UTF-8 -Wall -Wextra
CHOBJ = build/chargeur/entree.o $(patsubst $(BOOT)/%.c,build/chargeur/%.o,$(wildcard $(BOOT)/*.c))
chargeur: build/chargeur.elf
build/chargeur/%.o: $(BOOT)/%.c $(BOOT)/chargeur.h | build/chargeur
	$(CC) $(CHFLAGS) -c $< -o $@
build/chargeur/entree.o: $(BOOT)/entree.S | build/chargeur
	$(CC) -m32 -c $< -o $@
build/chargeur.elf: $(CHOBJ) $(BOOT)/lien.ld
	$(LD) -m elf_i386 -z max-page-size=0x1000 -T $(BOOT)/lien.ld -o $@ $(CHOBJ)
build/chargeur:
	mkdir -p $@
.PHONY: chargeur
