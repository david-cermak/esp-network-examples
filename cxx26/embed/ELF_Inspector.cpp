// Local Compiler Explorer demo.
// Compile with clang 20+ and:
//   -std=c++26 -I/home/david/temp/compiler-explorer/ext/ELFIO
//
// #embed runs in the compiler process, so "/proc/self/exe" is the compiler
// binary itself! Clang's launcher is a small (complete) ELF, making it a fun
// self-referential payload. GCC's cc1plus is hundreds of megabytes, so a
// limit(16MB) embed of it would just be a truncated ELF.

#include "/home/david/temp/compiler-explorer/ext/ELFIO/elfio/elfio.hpp"
#include "/home/david/temp/compiler-explorer/ext/ELFIO/elfio/elfio_note.hpp"
#include "/home/david/temp/compiler-explorer/ext/ELFIO/elfio/elfio_symbols.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>

using namespace ELFIO;

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc23-extensions"
#endif

static constexpr std::uint8_t elf_bytes[] = {
#embed "/proc/self/exe" limit(1024 * 1024)
};

static const char* class_name(unsigned char value)
{
    switch (value) {
        case ELFCLASS32: return "ELF32";
        case ELFCLASS64: return "ELF64";
        default: return "Unknown";
    }
}

static const char* endian_name(unsigned char value)
{
    switch (value) {
        case ELFDATA2LSB: return "Little endian";
        case ELFDATA2MSB: return "Big endian";
        default: return "Unknown";
    }
}

static const char* type_name(ELFIO::Elf_Half value)
{
    switch (value) {
        case ET_NONE: return "NONE";
        case ET_REL: return "REL";
        case ET_EXEC: return "EXEC";
        case ET_DYN: return "DYN (shared object / PIE)";
        case ET_CORE: return "CORE";
        default: return "Unknown";
    }
}

static const char* machine_name(ELFIO::Elf_Half value)
{
    switch (value) {
        case EM_386: return "x86";
        case EM_X86_64: return "x86-64";
        case EM_ARM: return "ARM";
        case EM_AARCH64: return "AArch64";
        case EM_RISCV: return "RISC-V";
        case EM_PPC64: return "PowerPC64";
        default: return "Unknown";
    }
}

static const char* os_abi_name(unsigned char value)
{
    switch (value) {
        case ELFOSABI_NONE: return "UNIX System V";
        case ELFOSABI_LINUX: return "Linux";
        default: return "Other";
    }
}

static const char* section_type_name(ELFIO::Elf_Word value)
{
    switch (value) {
        case SHT_NULL: return "NULL";
        case SHT_PROGBITS: return "PROGBITS";
        case SHT_SYMTAB: return "SYMTAB";
        case SHT_STRTAB: return "STRTAB";
        case SHT_RELA: return "RELA";
        case SHT_HASH: return "HASH";
        case SHT_DYNAMIC: return "DYNAMIC";
        case SHT_NOTE: return "NOTE";
        case SHT_NOBITS: return "NOBITS";
        case SHT_REL: return "REL";
        case SHT_SHLIB: return "SHLIB";
        case SHT_DYNSYM: return "DYNSYM";
        case SHT_INIT_ARRAY: return "INIT_ARRAY";
        case SHT_FINI_ARRAY: return "FINI_ARRAY";
        case SHT_PREINIT_ARRAY: return "PREINIT_ARRAY";
        case SHT_GNU_HASH: return "GNU_HASH";
        case SHT_GNU_versym: return "VERSYM";
        case SHT_GNU_verneed: return "VERNEED";
        case SHT_GNU_verdef: return "VERDEF";
        default: return "OTHER";
    }
}

static std::string section_flags(ELFIO::Elf_Xword flags)
{
    std::string result;
    if (flags & SHF_ALLOC) result += 'A';
    if (flags & SHF_WRITE) result += 'W';
    if (flags & SHF_EXECINSTR) result += 'X';
    return result.empty() ? "-" : result;
}

static std::string segment_flags(ELFIO::Elf_Word flags)
{
    std::string result;
    if (flags & PF_R) result += 'R';
    if (flags & PF_W) result += 'W';
    if (flags & PF_X) result += 'X';
    return result.empty() ? "-" : result;
}

static std::string build_id(const ELFIO::elfio& reader)
{
    for (const auto& sec : reader.sections) {
        if (sec->get_name() != ".note.gnu.build-id") continue;
        ELFIO::const_note_section_accessor notes(reader, sec.get());
        for (ELFIO::Elf_Word i = 0; i < notes.get_notes_num(); ++i) {
            ELFIO::Elf_Word note_type = 0;
            ELFIO::Elf_Word desc_size = 0;
            std::string name;
            char* desc = nullptr;
            if (!notes.get_note(i, note_type, name, desc, desc_size)) continue;
            if (note_type != NT_GNU_BUILD_ID || name != "GNU" || desc == nullptr) continue;
            static constexpr char hex[] = "0123456789abcdef";
            std::string result;
            for (ELFIO::Elf_Word j = 0; j < desc_size; ++j) {
                const auto byte = static_cast<unsigned char>(desc[j]);
                result += hex[byte >> 4];
                result += hex[byte & 0x0f];
            }
            return result;
        }
    }
    return {};
}

static std::string entry_bytes(const ELFIO::elfio& reader)
{
    const auto entry = reader.get_entry();
    for (const auto& seg : reader.segments) {
        if (seg->get_type() != PT_LOAD) continue;
        const auto start = seg->get_virtual_address();
        const auto filesz = seg->get_file_size();
        if (entry < start || entry >= start + filesz) continue;
        const auto offset = seg->get_offset() + (entry - start);
        if (offset >= sizeof(elf_bytes)) break;
        const auto count = std::min<std::size_t>(16, sizeof(elf_bytes) - offset);
        static constexpr char hex[] = "0123456789abcdef";
        std::string result;
        for (std::size_t i = 0; i < count; ++i) {
            if (i != 0) result += ' ';
            const auto byte = elf_bytes[offset + i];
            result += hex[byte >> 4];
            result += hex[byte & 0x0f];
        }
        return result;
    }
    return "(not mapped)";
}

int main()
{
    std::puts("ELF INSPECTOR");
    std::puts("=============");
    std::printf("Payload:      %zu bytes frozen from /proc/self/exe at compile time\n", sizeof(elf_bytes));
    std::printf("Magic:        %02x %02x %02x %02x\n", elf_bytes[0], elf_bytes[1], elf_bytes[2], elf_bytes[3]);

    std::string bytes(reinterpret_cast<const char*>(elf_bytes), sizeof(elf_bytes));
    std::istringstream stream(bytes, std::ios::binary);

    ELFIO::elfio reader;
    if (!reader.load(stream)) {
        std::puts("\nNot a complete ELF file!");
        return 1;
    }

    std::printf("Class:        %s\n", class_name(reader.get_class()));
    std::printf("Endianness:   %s\n", endian_name(reader.get_encoding()));
    std::printf("Type:         %s\n", type_name(reader.get_type()));
    std::printf("Machine:      %s\n", machine_name(reader.get_machine()));
    std::printf("OS/ABI:       %s\n", os_abi_name(reader.get_os_abi()));
    std::printf("Entry point:  0x%llx\n", static_cast<unsigned long long>(reader.get_entry()));
    std::printf("Entry bytes:  %s\n", entry_bytes(reader).c_str());

    const std::string id = build_id(reader);
    if (!id.empty()) std::printf("Build ID:     %s\n", id.c_str());

    std::printf("\nSECTIONS (%u)\n----------\n", static_cast<unsigned>(reader.sections.size()));
    const ELFIO::section* largest = nullptr;
    for (const auto& sec : reader.sections) {
        if (sec->get_name().empty()) continue;
        if (largest == nullptr || sec->get_size() > largest->get_size()) largest = sec.get();
        std::printf("  %-24s %9llu bytes  %-10s %s\n",
            sec->get_name().c_str(),
            static_cast<unsigned long long>(sec->get_size()),
            section_type_name(sec->get_type()),
            section_flags(sec->get_flags()).c_str());
    }

    std::puts("\nLOAD SEGMENTS");
    std::puts("-------------");
    for (const auto& seg : reader.segments) {
        if (seg->get_type() != PT_LOAD) continue;
        std::printf("  vaddr 0x%08llx  file 0x%08llx  mem 0x%08llx  %s\n",
            static_cast<unsigned long long>(seg->get_virtual_address()),
            static_cast<unsigned long long>(seg->get_file_size()),
            static_cast<unsigned long long>(seg->get_memory_size()),
            segment_flags(seg->get_flags()).c_str());
    }

    std::puts("\nSYMBOLS");
    std::puts("-------");
    for (const auto& sec : reader.sections) {
        const auto type = sec->get_type();
        if (type != SHT_SYMTAB && type != SHT_DYNSYM) continue;
        ELFIO::const_symbol_section_accessor symbols(reader, sec.get());
        const auto count = symbols.get_symbols_num();
        std::size_t functions = 0;
        for (ELFIO::Elf_Xword i = 0; i < count; ++i) {
            std::string name;
            ELFIO::Elf64_Addr value = 0;
            ELFIO::Elf_Xword size = 0;
            unsigned char bind = 0;
            unsigned char symbol_type = 0;
            ELFIO::Elf_Half section_index = 0;
            unsigned char other = 0;
            if (symbols.get_symbol(i, name, value, size, bind, symbol_type, section_index, other) &&
                symbol_type == STT_FUNC) {
                ++functions;
            }
        }
        std::printf("  %-10s %llu symbols (%zu functions)\n",
            sec->get_name().c_str(),
            static_cast<unsigned long long>(count),
            functions);
    }

    if (largest != nullptr) {
        std::printf("\nLargest section: %s (%llu bytes)\n",
            largest->get_name().c_str(),
            static_cast<unsigned long long>(largest->get_size()));
    }
    return 0;
}
