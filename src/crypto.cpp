#include "crypto.h"

#include <cstdint>
#include <random>

namespace {

const std::uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

inline std::uint32_t rotr(std::uint32_t x, int n) {
    return (x >> n) | (x << (32 - n));
}

// Потоковый SHA-256. Объект можно копировать: так HMAC один раз обрабатывает ключ.
class Sha256 {
public:
    Sha256() { reset(); }

    void update(const unsigned char* data, std::size_t length) {
        bitLength_ += static_cast<std::uint64_t>(length) * 8;

        while (length > 0) {
            std::size_t space = 64 - bufferLength_;
            std::size_t chunk = length < space ? length : space;

            for (std::size_t i = 0; i < chunk; ++i) {
                buffer_[bufferLength_ + i] = data[i];
            }

            bufferLength_ += chunk;
            data += chunk;
            length -= chunk;

            if (bufferLength_ == 64) {
                processBlock(buffer_);
                bufferLength_ = 0;
            }
        }
    }

    void update(const std::string& data) {
        update(reinterpret_cast<const unsigned char*>(data.data()), data.size());
    }

    // Завершает вычисление на копии, исходный объект остаётся пригодным.
    std::string finish() const {
        Sha256 copy = *this;
        const std::uint64_t totalBits = copy.bitLength_;

        const unsigned char one = 0x80;
        copy.update(&one, 1);

        const unsigned char zero = 0;
        while (copy.bufferLength_ != 56) {
            copy.update(&zero, 1);
        }

        unsigned char length[8];
        for (int i = 0; i < 8; ++i) {
            length[i] = static_cast<unsigned char>(totalBits >> (56 - 8 * i));
        }
        copy.update(length, 8);

        std::string digest(32, '\0');
        for (int i = 0; i < 8; ++i) {
            digest[4 * i] = static_cast<char>(copy.state_[i] >> 24);
            digest[4 * i + 1] = static_cast<char>(copy.state_[i] >> 16);
            digest[4 * i + 2] = static_cast<char>(copy.state_[i] >> 8);
            digest[4 * i + 3] = static_cast<char>(copy.state_[i]);
        }
        return digest;
    }

private:
    void reset() {
        state_[0] = 0x6a09e667; state_[1] = 0xbb67ae85;
        state_[2] = 0x3c6ef372; state_[3] = 0xa54ff53a;
        state_[4] = 0x510e527f; state_[5] = 0x9b05688c;
        state_[6] = 0x1f83d9ab; state_[7] = 0x5be0cd19;
        bitLength_ = 0;
        bufferLength_ = 0;
    }

    void processBlock(const unsigned char* block) {
        std::uint32_t w[64];

        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(block[4 * i]) << 24) |
                   (static_cast<std::uint32_t>(block[4 * i + 1]) << 16) |
                   (static_cast<std::uint32_t>(block[4 * i + 2]) << 8) |
                   static_cast<std::uint32_t>(block[4 * i + 3]);
        }

        for (int i = 16; i < 64; ++i) {
            std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        std::uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];

        for (int i = 0; i < 64; ++i) {
            std::uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            std::uint32_t ch = (e & f) ^ (~e & g);
            std::uint32_t t1 = h + s1 + ch + K[i] + w[i];
            std::uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            std::uint32_t t2 = s0 + maj;

            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }

        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
        state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
    }

    std::uint32_t state_[8];
    std::uint64_t bitLength_;
    unsigned char buffer_[64];
    std::size_t bufferLength_;
};

// HMAC с заранее обработанным ключом: для PBKDF2 это почти вдвое быстрее.
class Hmac {
public:
    explicit Hmac(const std::string& key) {
        std::string k = key.size() > 64 ? sha256(key) : key;
        k.resize(64, '\0');

        std::string ipad(64, '\0');
        std::string opad(64, '\0');
        for (std::size_t i = 0; i < 64; ++i) {
            ipad[i] = static_cast<char>(k[i] ^ 0x36);
            opad[i] = static_cast<char>(k[i] ^ 0x5c);
        }

        inner_.update(ipad);
        outer_.update(opad);
    }

    std::string compute(const std::string& data) const {
        Sha256 inner = inner_;
        inner.update(data);
        std::string innerDigest = inner.finish();

        Sha256 outer = outer_;
        outer.update(innerDigest);
        return outer.finish();
    }

private:
    Sha256 inner_;
    Sha256 outer_;
};

} // namespace

std::string sha256(const std::string& data) {
    Sha256 hash;
    hash.update(data);
    return hash.finish();
}

std::string hmacSha256(const std::string& key, const std::string& data) {
    return Hmac(key).compute(data);
}

std::string pbkdf2HmacSha256(const std::string& password,
                             const std::string& salt,
                             int iterations,
                             std::size_t dkLen) {
    if (iterations < 1) iterations = 1;

    const Hmac hmac(password);
    std::string result;

    for (std::uint32_t block = 1; result.size() < dkLen; ++block) {
        std::string counter(4, '\0');
        counter[0] = static_cast<char>(block >> 24);
        counter[1] = static_cast<char>(block >> 16);
        counter[2] = static_cast<char>(block >> 8);
        counter[3] = static_cast<char>(block);

        std::string u = hmac.compute(salt + counter);
        std::string t = u;

        for (int i = 1; i < iterations; ++i) {
            u = hmac.compute(u);
            for (std::size_t j = 0; j < t.size(); ++j) {
                t[j] = static_cast<char>(t[j] ^ u[j]);
            }
        }

        result += t;
    }

    result.resize(dkLen);
    return result;
}

std::string toHex(const std::string& bytes) {
    static const char digits[] = "0123456789abcdef";

    std::string hex;
    hex.reserve(bytes.size() * 2);

    for (unsigned char c : bytes) {
        hex += digits[c >> 4];
        hex += digits[c & 0x0F];
    }

    return hex;
}

bool fromHex(const std::string& hex, std::string& bytes) {
    if (hex.size() % 2 != 0) return false;

    auto value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    std::string result;
    result.reserve(hex.size() / 2);

    for (std::size_t i = 0; i < hex.size(); i += 2) {
        int high = value(hex[i]);
        int low = value(hex[i + 1]);
        if (high < 0 || low < 0) return false;
        result += static_cast<char>((high << 4) | low);
    }

    bytes = result;
    return true;
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;

    unsigned char difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        difference = static_cast<unsigned char>(
            difference | (static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i])));
    }

    return difference == 0;
}

std::string randomHex(std::size_t byteCount) {
    std::random_device device;

    std::string bytes;
    bytes.reserve(byteCount);

    for (std::size_t i = 0; i < byteCount; ++i) {
        bytes += static_cast<char>(device() & 0xFF);
    }

    return toHex(bytes);
}
