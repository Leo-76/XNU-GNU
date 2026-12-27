# make COTE=gnu|xnu construit un noyau ; make iso construit tout le CD (voir construire.sh)
CROSS ?= x86_64-elf-
CC = $(CROSS)gcc
LD = $(CROSS)ld
OBJCOPY = $(CROSS)objcopy
COTE ?= xnu
B = build/$(COTE)
C = commun/usr
S = $(COTE)/usr
COMMUN = -std=gnu11 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -mno-red-zone -fno-asynchronous-unwind-tables -fcf-protection=none -fno-tree-loop-distribute-patterns -Wall -Wextra -Wno-unused-parameter -I$(C)/include -I$(S)/include
KFLAGS = $(COMMUN) -mgeneral-regs-only -mcmodel=kernel -I$(C)/sys/h -I$(S)/sys/h
UFLAGS = $(COMMUN) -mcmodel=small -ffunction-sections -I$(C)/src/cmd/sh -I$(S)/src/cmd

ENTETES = $(wildcard $(C)/src/cmd/pdp11/*.h $(C)/include/*.h $(S)/include/*.h $(C)/sys/h/*.h $(S)/sys/h/*.h $(C)/src/cmd/sh/*.h $(S)/src/cmd/*.h)
KDIRS = $(C)/sys/sys $(C)/sys/dev $(S)/sys/sys
KSRC = $(wildcard $(addsuffix /*.c,$(KDIRS)) $(C)/sys/sys/*.S)
# boot.o en premier : il porte l'entete Multiboot
KOBJ = $(B)/k/boot.o $(filter-out $(B)/k/boot.o,$(addprefix $(B)/k/,$(addsuffix .o,$(notdir $(basename $(KSRC))))))
LDIRS = $(C)/src/libc/gen $(C)/src/libc/stdio $(C)/src/libc/sys $(S)/src/libc/sys
LSRC = $(wildcard $(addsuffix /*.c,$(LDIRS)))
LOBJ = $(addprefix $(B)/l/,$(addsuffix .o,$(notdir $(basename $(LSRC))))) $(B)/l/crt0.o $(B)/l/retour.o
SHOBJ = $(patsubst $(C)/src/cmd/sh/%.c,$(B)/sh/%.o,$(wildcard $(C)/src/cmd/sh/*.c))
CMDS = $(sort $(notdir $(basename $(wildcard $(C)/src/cmd/*.c $(S)/src/cmd/*.c))))
BINS = $(addprefix $(B)/bin/,sh pdp11 $(CMDS))
PDP = $(C)/src/cmd/pdp11
LDU = $(C)/src/libc/csu/user.ld
LDK = $(C)/sys/conf/linker.ld

all: $(B)/noyau.elf

vpath %.c $(KDIRS)
$(B)/k/%.o: %.c $(ENTETES) | $(B)/k
	$(CC) $(KFLAGS) -c $< -o $@
$(B)/k/%.o: $(C)/sys/sys/%.S | $(B)/k
	$(CC) -c $< -o $@

define regle
$(B)/$(1)/%.o: $(2)/%.c $(ENTETES) | $(B)/$(1)
	$$(CC) $$(UFLAGS) -c $$< -o $$@
endef
$(foreach d,$(LDIRS),$(eval $(call regle,l,$(d))))
$(eval $(call regle,sh,$(C)/src/cmd/sh))
$(eval $(call regle,pdp,$(PDP)))
$(eval $(call regle,c,$(C)/src/cmd))
$(eval $(call regle,c,$(S)/src/cmd))
$(B)/l/crt0.o: $(C)/src/libc/csu/crt0.S | $(B)/l
	$(CC) -c $< -o $@
$(B)/l/retour.o: $(S)/src/libc/sys/retour.S | $(B)/l
	$(CC) -c $< -o $@

LIER = $(LD) -static -s --gc-sections -z max-page-size=0x1000 -T $(LDU) -o $@ $(filter %.o,$^)
$(B)/bin/sh: $(SHOBJ) $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)
$(B)/bin/pdp11: $(patsubst $(PDP)/%.c,$(B)/pdp/%.o,$(wildcard $(PDP)/*.c)) $(B)/l/setjmp.o $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)
$(B)/l/setjmp.o: $(C)/src/libc/gen/setjmp.S | $(B)/l
	$(CC) -c $< -o $@
$(B)/bin/%: $(B)/c/%.o $(LOBJ) $(LDU) | $(B)/bin
	$(LIER)

# les programmes sont incorpores au noyau, qui les installe dans /bin au demarrage
build/unix.arc: unix/preparer.py $(wildcard unix/*.gz $(PDP)/*.[ch] $(C)/src/pdp11/libc/*/*.c */usr/src/pdp11/*/*.c */usr/src/pdp11/libc/*/*.c)
	python3 unix/preparer.py
$(B)/k/binaires.o: $(BINS) build/unix.arc | $(B)/k
	{ echo '.section .rodata'; for p in sh pdp11 $(CMDS); do printf '.balign 16\nd_%s: .incbin "$(B)/bin/%s"\nf_%s:\nn_%s: .asciz "%s"\n' $$p $$p $$p $$p $$p; done; \
	  printf '.balign 8\n.global binaires\nbinaires:\n'; for p in sh pdp11 $(CMDS); do echo ".quad n_$$p, d_$$p, f_$$p"; done; echo '.quad 0, 0, 0'; printf '.balign 16\n.global unix_arc\nunix_arc: .incbin "build/unix.arc"\n'; } > $(B)/k/binaires.S
	$(CC) -c $(B)/k/binaires.S -o $@

$(B)/noyau64.elf: $(KOBJ) $(B)/k/binaires.o $(LDK)
	$(LD) -z max-page-size=0x1000 -T $(LDK) -o $@ $(KOBJ) $(B)/k/binaires.o
# Multiboot 1 exige une enveloppe ELF 32 bits
$(B)/noyau.elf: $(B)/noyau64.elf
	$(OBJCOPY) -O elf32-i386 $< $@

$(B)/k $(B)/l $(B)/sh $(B)/pdp $(B)/c $(B)/bin:
	mkdir -p $@

iso:
	sh construire.sh
clean:
	rm -rf build
.PHONY: all iso clean
.SECONDARY:

# le chargeur a menu (32 bits)
BOOT = commun/usr/sys/boot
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
