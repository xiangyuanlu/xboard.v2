#ifndef XLSX_DECODE_H_
#define XLSX_DECODE_H_

#include <cstdint>
#include <string>
#include <vector>

bool LoadEncryptedTemplateToMemory(
    const std::string& file_path,
    std::vector<std::uint8_t>& decrypted_data);

#endif
