#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace title_profile {
constexpr uint32_t timestamp = 1794606036;
constexpr uint32_t imageSize = 0x0B06D000;

// Match the loaded image identity rather than an executable or host name.
// All bounds are checked before reading fields from local or remote headers.
inline bool matches(const void* bytes, size_t length, uint32_t mappedSize) {
    if (!bytes || length < sizeof(IMAGE_DOS_HEADER) || mappedSize != imageSize) return false;
    IMAGE_DOS_HEADER dos{};
    std::memcpy(&dos, bytes, sizeof(dos));
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0) return false;
    size_t offset = static_cast<size_t>(dos.e_lfanew);
    if (offset > length || length-offset < sizeof(IMAGE_NT_HEADERS64)) return false;
    IMAGE_NT_HEADERS64 nt{};
    std::memcpy(&nt, static_cast<const uint8_t*>(bytes)+offset, sizeof(nt));
    return nt.Signature == IMAGE_NT_SIGNATURE &&
        nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
        nt.FileHeader.SizeOfOptionalHeader >= sizeof(IMAGE_OPTIONAL_HEADER64) &&
        nt.FileHeader.TimeDateStamp == timestamp &&
        nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
        nt.OptionalHeader.SizeOfImage == imageSize;
}
}
