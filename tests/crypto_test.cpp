// Проверка криптографических функций по эталонным значениям
// (NIST FIPS 180-4, RFC 4231, RFC 7914 / RFC 6070-стиль для PBKDF2-HMAC-SHA256;
// значения подтверждены стандартной библиотекой Python hashlib/hmac).
#include "crypto.h"

#include <iostream>
#include <string>

static int passed = 0;
static int failed = 0;

static void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[OK] " << name << '\n';
        ++passed;
    }
    else {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

static std::string hex(const std::string& bytes) { return toHex(bytes); }

int main() {
    std::cout << "=== CRYPTO TEST ===\n\n";

    // SHA-256
    check(hex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "SHA-256: empty string");
    check(hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256: \"abc\"");
    check(hex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))
              == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256: 448-bit message");
    check(hex(sha256(std::string(1000000, 'a')))
              == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
          "SHA-256: one million 'a'");
    check(hex(sha256(std::string(55, 'a')))
              == "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318",
          "SHA-256: 55 bytes (padding fits in one block)");
    check(hex(sha256(std::string(56, 'a')))
              == "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a",
          "SHA-256: 56 bytes (padding needs a second block)");
    check(hex(sha256(std::string(64, 'a')))
              == "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb",
          "SHA-256: 64 bytes (exactly one block)");
    check(sha256("abc").size() == 32, "SHA-256: digest is 32 bytes");
    check(hex(sha256(std::string("a\0b", 3)))
              != hex(sha256(std::string("a\0c", 3))),
          "SHA-256: zero bytes inside data are hashed");

    // HMAC-SHA256
    check(hex(hmacSha256(std::string(20, '\x0b'), "Hi There"))
              == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",
          "HMAC-SHA256: RFC 4231 test case 1");
    check(hex(hmacSha256("Jefe", "what do ya want for nothing?"))
              == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
          "HMAC-SHA256: RFC 4231 test case 2");
    check(hex(hmacSha256(std::string(131, '\xaa'),
                         "Test Using Larger Than Block-Size Key - Hash Key First"))
              == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54",
          "HMAC-SHA256: key longer than block size");

    // PBKDF2-HMAC-SHA256
    check(hex(pbkdf2HmacSha256("password", "salt", 1, 32))
              == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b",
          "PBKDF2: 1 iteration");
    check(hex(pbkdf2HmacSha256("password", "salt", 2, 32))
              == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43",
          "PBKDF2: 2 iterations");
    check(hex(pbkdf2HmacSha256("password", "salt", 4096, 32))
              == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a",
          "PBKDF2: 4096 iterations");
    check(hex(pbkdf2HmacSha256("passwordPASSWORDpassword",
                               "saltSALTsaltSALTsaltSALTsaltSALTsalt", 4096, 40))
              == "348c89dbcbd32b2f32d814b8116e84cf2b17347ebc1800181c4e2a1fb8dd53e1c635518c7dac47e9",
          "PBKDF2: output longer than one block (40 bytes)");

    std::string saltBytes;
    fromHex("000102030405060708090a0b0c0d0e0f", saltBytes);
    check(hex(pbkdf2HmacSha256("пароль123", saltBytes, 1000, 32))
              == "bed5022bdc6437359f742d7de9dfd8a5b66702734cf148bbc18a3073c778b037",
          "PBKDF2: Cyrillic password, binary salt");

    // Hex
    check(toHex(std::string("\x00\xff\x10", 3)) == "00ff10", "toHex");

    std::string bytes;
    check(fromHex("00FF10", bytes) && bytes == std::string("\x00\xff\x10", 3), "fromHex: upper case");
    check(!fromHex("abc", bytes), "fromHex: odd length rejected");
    check(!fromHex("zz", bytes), "fromHex: invalid characters rejected");
    check(fromHex("", bytes) && bytes.empty(), "fromHex: empty string");

    // Сравнение и случайные значения
    check(constantTimeEquals("abc", "abc"), "constantTimeEquals: equal");
    check(!constantTimeEquals("abc", "abd"), "constantTimeEquals: different");
    check(!constantTimeEquals("abc", "abcd"), "constantTimeEquals: different length");
    check(constantTimeEquals("", ""), "constantTimeEquals: empty strings");

    std::string a = randomHex(16);
    std::string b = randomHex(16);
    check(a.size() == 32 && b.size() == 32, "randomHex: length is twice the byte count");
    check(a != b, "randomHex: two values differ");
    check(fromHex(a, bytes) && bytes.size() == 16, "randomHex: valid hex");

    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll crypto tests passed!\n";
        return 0;
    }

    return 1;
}
