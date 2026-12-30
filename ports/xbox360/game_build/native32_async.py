"""Fixup nativi dei lettori file MUSASHI. Nessuna modifica al port desktop."""
def replace_once(data, old, new, rel):
    old, new = old.encode(), new.encode()
    if data.count(old) != 1:
        raise ValueError(f"{rel}: fixup async non univoco: {old[:80]!r}")
    return data.replace(old, new, 1)


def apply_async_fixups(rel, data):
    if rel == "MUSASHI/CMFile2.hpp":
        data = replace_once(data,
            "\t\tDWORD low;\n\t\tDWORD high;",
            "#if defined(JET2_XBOX360_TARGET) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__\n"
            "\t\tDWORD high;\n\t\tDWORD low;\n"
            "#else\n\t\tDWORD low;\n\t\tDWORD high;\n#endif", rel)

    if rel == "MUSASHI/AsyncFile.cpp":
        data = replace_once(data,
            "\tthis->overlapped.Offset = ((Offset64 *)start)->low;\n"
            "\tthis->overlapped.OffsetHigh = ((Offset64 *)start)->high;",
            "\t// Il membro ULONGLONG dell'oggetto packed puo essere allineato a 4 byte.\n"
            "\tULONGLONG nativeOffset;\n"
            "\tmemcpy(&nativeOffset, start, sizeof(nativeOffset));\n"
            "\tthis->overlapped.Offset = (DWORD)nativeOffset;\n"
            "\tthis->overlapped.OffsetHigh = (DWORD)(nativeOffset >> 32);", rel)
        # Anche lo staging PC ha gia corretto il valore non inizializzato dell'EOF originale.
        raw = "DWORD count, DWORD * done) {\n\tHRESULT hr;\n\tmemset(&this->overlapped"
        fixed = "DWORD count, DWORD * done) {\n\tHRESULT hr = S_OK;   // at the end of the file\n\tmemset(&this->overlapped"
        new = "DWORD count, DWORD * done) {\n\tHRESULT hr = S_FALSE;\n\tmemset(&this->overlapped"
        if raw.encode() in data:
            data = replace_once(data, raw, new, rel)
        elif fixed.encode() in data:
            data = replace_once(data, fixed, new, rel)
        else:
            raise ValueError(f"{rel}: inizializzazione ReadOverlapped non riconosciuta")

    if rel == "MUSASHI/CMFile2.cpp":
        # LONG deve corrispondere al typedef XTL Win32, non al long dell'host.
        for member in ("position", "blockStart"):
            old = f"long high = this->{member}.high;"
            new = f"LONG high = static_cast<LONG>(this->{member}.high);"
            if old.encode() in data:
                data = replace_once(data,old,new,rel)
            else:
                data = replace_once(data,f"LONG high = this->{member}.high;",new,rel)

    if rel in ("MUSASHI/CMFile2.cpp", "MUSASHI/AsyncFile.cpp"):
        # Evitare overflow start+count e leggere solo i byte realmente restituiti
        # dal refill, anche se il file e stato troncato dopo Open().
        data = replace_once(data,
            "ULONGLONG end = (this->position.value + count < this->size.value) ? this->position.value + count : this->size.value;",
            "ULONGLONG end = start < this->size.value && (ULONGLONG)count < this->size.value - start ? start + count : this->size.value;", rel)
        data = replace_once(data,
            "DWORD offset = (DWORD)cur - this->blockStart.low;\n"
            "\t\t\t\t\t\tDWORD n = count - total;\n"
            "\t\t\t\t\t\tDWORD available = this->blockSize - offset;\n"
            "\t\t\t\t\t\tif (!(n < available)) {\n"
            "\t\t\t\t\t\t\tn = available;\n"
            "\t\t\t\t\t\t}",
            "// Fine anticipata del file: nessun avanzamento o accesso a buffer non letto.\n"
            "\t\t\t\t\t\tif (cur < this->blockStart.value || cur >= this->blockEnd.value) break;\n"
            "\t\t\t\t\t\tDWORD offset = (DWORD)(cur - this->blockStart.value);\n"
            "\t\t\t\t\t\tDWORD n = count - total;\n"
            "\t\t\t\t\t\tULONGLONG available = this->blockEnd.value - cur;\n"
            "\t\t\t\t\t\tif ((ULONGLONG)n > available) n = (DWORD)available;\n"
            "\t\t\t\t\t\tif ((ULONGLONG)n > end - cur) n = (DWORD)(end - cur);\n"
            "\t\t\t\t\t\tif (offset > this->blockSize || n > this->blockSize - offset) { hr = E_FAIL; goto finish; }\n"
            "\t\t\t\t\t\tif (!n) break;", rel)
    if rel == "MUSASHI/CAlertableThread.hpp":
        data = replace_once(data, '#include "CEventGroup.hpp"\n',
            '#include "CEventGroup.hpp"\nextern "C" int __stdcall HostTrySuspendAlertableThread(HANDLE thread);\n', rel)
        raw = "\t\t\tSuspendThread(this->thread);\n\t\t\treturn S_OK;"
        edited = "\t\t\tHostSuspendThread(this->thread);\n\t\t\treturn S_OK;"
        new = "\t\t\treturn HostTrySuspendAlertableThread(this->thread) ? S_OK : E_FAIL;"
        if raw.encode() in data:
            data = replace_once(data,raw,new,rel)
        elif edited.encode() in data:
            data = replace_once(data,edited,new,rel)
        else:
            raise ValueError(f"{rel}: Suspend non riconosciuto")

    return data
