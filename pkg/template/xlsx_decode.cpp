#include "xlsx_decode.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "micro_aes.h"
#include "picosha2.h"

namespace {

constexpr std::size_t kKeyCount = 4;
constexpr std::uint8_t kVersionByte = 1;
constexpr std::size_t kNonceSize = 12;
constexpr std::size_t kTagSize = 16;
constexpr std::size_t kHeaderSize = 1 + 1 + kNonceSize;

using KeyBytes = std::array<std::uint8_t, 32>;

const std::array<std::string, kKeyCount> kDefaultKeys = {
    "alpha", "beta", "gamma", "delta"
};

KeyBytes HashKey(const std::string& key) {
    KeyBytes hashed{};
    picosha2::hash256(key.begin(), key.end(), hashed.begin(), hashed.end());
    return hashed;
}

bool ReadFileBytes(const std::string& file_path,
                   std::vector<std::uint8_t>& file_data) {
    std::ifstream input(file_path, std::ios::binary);
    if (!input) {
        return false;
    }

    file_data.assign(std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>());
    return input.good() || input.eof();
}

bool ParseCiphertext(const std::vector<std::uint8_t>& ciphertext,
                     std::array<std::uint8_t, kNonceSize>& nonce,
                     const std::uint8_t*& encrypted,
                     std::size_t& encrypted_size) {
    if (ciphertext.size() < kHeaderSize + kTagSize) {
        return false;
    }
    if (ciphertext[0] != kVersionByte) {
        return false;
    }

    std::copy_n(ciphertext.begin() + 2, kNonceSize, nonce.begin());
    encrypted = ciphertext.data() + kHeaderSize;
    encrypted_size = ciphertext.size() - kHeaderSize;
    return true;
}

bool TryDecryptWithKey(const KeyBytes& key,
                       const std::array<std::uint8_t, kNonceSize>& nonce,
                       const std::uint8_t* encrypted,
                       std::size_t encrypted_size,
                       std::vector<std::uint8_t>& plaintext) {
    const std::size_t cipher_size = encrypted_size - kTagSize;
    plaintext.assign(cipher_size, 0);

    const char result = AES_GCM_decrypt(
        key.data(), nonce.data(), nullptr, 0, encrypted, cipher_size,
        plaintext.data());
    if (result == M_RESULT_SUCCESS) {
        return true;
    }

    plaintext.clear();
    return false;
}

std::array<KeyBytes, kKeyCount> BuildHashedKeys() {
    std::array<KeyBytes, kKeyCount> keys{};
    for (std::size_t i = 0; i < kKeyCount; ++i) {
        keys[i] = HashKey(kDefaultKeys[i]);
    }
    return keys;
}

}  // namespace

bool LoadEncryptedTemplateToMemory(
    const std::string& file_path,
    std::vector<std::uint8_t>& decrypted_data) {
    decrypted_data.clear();

    std::vector<std::uint8_t> ciphertext;
    if (!ReadFileBytes(file_path, ciphertext)) {
        return false;
    }

    std::array<std::uint8_t, kNonceSize> nonce{};
    const std::uint8_t* encrypted = nullptr;
    std::size_t encrypted_size = 0;
    if (!ParseCiphertext(ciphertext, nonce, encrypted, encrypted_size)) {
        return false;
    }

    const auto keys = BuildHashedKeys();
    for (const auto& key : keys) {
        if (TryDecryptWithKey(key, nonce, encrypted, encrypted_size,
                              decrypted_data)) {
            return true;
        }
    }

    decrypted_data.clear();
    return false;
}
