"""Propagazione di costanti minima su codice MIPS: ricava gli argomenti delle chiamate `jal`."""
import struct

GP, SP = 28, 29
# Registri non preservati da una chiamata (at, v0-v1, a0-a3, t0-t9, ra).
CALLER_SAVED = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 31)


def signed16(value):
    return value - 0x10000 if value & 0x8000 else value


def step(word, regs):
    """Aggiorna i registri noti; ciò che non è riconosciuto invalida la destinazione."""
    op, rs, rt, rd = word >> 26, (word >> 21) & 31, (word >> 16) & 31, (word >> 11) & 31
    imm, funct = word & 0xFFFF, word & 0x3F
    value = None
    if op == 0x0F:  # lui
        dest, value = rt, imm << 16
    elif op in (0x09, 0x19):  # addiu, daddiu
        dest = rt
        if rs in regs:
            value = (regs[rs] + signed16(imm)) & 0xFFFFFFFF
    elif op == 0x0D:  # ori
        dest = rt
        if rs in regs:
            value = regs[rs] | imm
    elif op == 0 and funct in (0x21, 0x25, 0x2D):  # addu, or, daddu
        dest = rd
        if rs in regs and rt in regs:
            value = (regs[rs] | regs[rt]) if funct == 0x25 else (regs[rs] + regs[rt]) & 0xFFFFFFFF
    elif op == 0:
        dest = rd
    elif 0x08 <= op <= 0x0E or 0x20 <= op <= 0x27 or op in (0x1A, 0x1B, 0x1E, 0x37):
        dest = rt  # altre operazioni con immediato e caricamenti
    else:
        return
    if not dest:
        return
    if value is None:
        regs.pop(dest, None)
    else:
        regs[dest] = value


def calls(words, base, gp):
    """Genera (inizio_funzione, indirizzo_chiamata, destinazione, registri_noti).

    L'inizio funzione è l'ultimo `addiu sp, sp, -N` incontrato: è un'euristica.
    La scansione è lineare e non segue i salti.
    """
    initial = {0: 0, GP: gp}
    regs, start = dict(initial), base
    pending = None  # istruzione di salto in attesa del delay slot
    for index, word in enumerate(words):
        address = base + 4 * index
        if word >> 16 == 0x27BD and word & 0x8000:
            regs, start = dict(initial), address
        step(word, regs)
        if pending is not None:
            call_address, target = pending
            pending = None
            if target is not None:
                yield start, call_address, target, dict(regs)
            for register in CALLER_SAVED:
                regs.pop(register, None)
        if word >> 26 == 3:  # jal
            pending = (address, ((address + 4) & 0xF0000000) | ((word & 0x03FFFFFF) << 2))


def words_of(data):
    return struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4])
