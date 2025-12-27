#include "rfb_security.hpp"
#include <random>
#include <cstring>
#include <stdexcept>

namespace rfb {

// SecurityNone implementation

SecurityType SecurityNone::get_type() const {
    return SecurityType::None;
}

std::vector<U8> SecurityNone::generate_challenge() {
    // None security type requires no challenge
    return std::vector<U8>();
}

bool SecurityNone::verify_response(const std::vector<U8>& response) {
    // None security type always succeeds
    return true;
}

std::vector<U8> SecurityNone::process_challenge(const std::vector<U8>& challenge) {
    // None security type requires no response
    return std::vector<U8>();
}

// SecurityVNCAuth implementation

SecurityVNCAuth::SecurityVNCAuth(const std::string& password)
    : password_(password), is_client_(false) {
}

SecurityVNCAuth::SecurityVNCAuth(const std::string& password, bool is_client)
    : password_(password), is_client_(is_client) {
}

SecurityType SecurityVNCAuth::get_type() const {
    return SecurityType::VNCAuthentication;
}

std::vector<U8> SecurityVNCAuth::generate_challenge() {
    // Generate random 16-byte challenge
    challenge_.resize(16);
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);
    
    for (size_t i = 0; i < 16; ++i) {
        challenge_[i] = static_cast<U8>(dis(gen));
    }
    
    return challenge_;
}

bool SecurityVNCAuth::verify_response(const std::vector<U8>& response) {
    if (response.size() != 16) {
        return false;
    }
    
    // Encrypt the challenge with our password to get expected response
    std::vector<U8> expected = des_encrypt(challenge_, password_);
    
    // Compare response with expected
    return response == expected;
}

std::vector<U8> SecurityVNCAuth::process_challenge(const std::vector<U8>& challenge) {
    if (challenge.size() != 16) {
        throw std::runtime_error("Invalid challenge size");
    }
    
    // Encrypt the challenge with password
    return des_encrypt(challenge, password_);
}

// DES encryption implementation
// Note: This is a simplified implementation for VNC authentication
// VNC uses DES in a specific way with bit reversals

namespace {
    // DES S-boxes and permutation tables would go here
    // For a complete implementation, these tables are required
    
    // Reverse bits in a byte (VNC specific requirement)
    U8 reverse_bits(U8 byte) {
        U8 result = 0;
        for (int i = 0; i < 8; ++i) {
            result |= ((byte >> i) & 1) << (7 - i);
        }
        return result;
    }
    
    // Simple DES block cipher placeholder
    // A real implementation would use proper DES algorithm
    void des_encrypt_block(const U8* input, U8* output, const U8* key) {
        // This is a placeholder - a real DES implementation would go here
        // For now, just copy and XOR with key (NOT SECURE - placeholder only)
        for (int i = 0; i < 8; ++i) {
            output[i] = input[i] ^ key[i];
        }
    }
}

std::vector<U8> SecurityVNCAuth::des_encrypt(const std::vector<U8>& data, const std::string& key) {
    // Prepare key: truncate to 8 chars or pad with nulls
    U8 des_key[8] = {0};
    size_t key_len = key.length() > 8 ? 8 : key.length();
    for (size_t i = 0; i < key_len; ++i) {
        // VNC requires bit reversal of each key byte
        des_key[i] = reverse_bits(static_cast<U8>(key[i]));
    }
    
    // Encrypt data in 8-byte blocks
    std::vector<U8> result(data.size());
    for (size_t i = 0; i < data.size(); i += 8) {
        des_encrypt_block(&data[i], &result[i], des_key);
    }
    
    return result;
}

// Factory function

std::unique_ptr<SecurityHandler> create_security_handler(SecurityType type, const std::string& password) {
    switch (type) {
        case SecurityType::None:
            return std::make_unique<SecurityNone>();
        case SecurityType::VNCAuthentication:
            return std::make_unique<SecurityVNCAuth>(password);
        default:
            throw std::runtime_error("Unsupported security type");
    }
}

}
