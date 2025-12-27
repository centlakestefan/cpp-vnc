#ifndef RFB_SECURITY_HPP
#define RFB_SECURITY_HPP

#include "rfb_types.hpp"
#include <vector>
#include <string>
#include <memory>

namespace rfb {

// Security type interface
class SecurityHandler {
public:
    virtual ~SecurityHandler() = default;
    
    // Get the security type this handler implements
    virtual SecurityType get_type() const = 0;
    
    // Server side: Generate security-specific data to send to client
    // Returns the data to send, or empty vector if no data needed
    virtual std::vector<U8> generate_challenge() = 0;
    
    // Server side: Verify client response
    // Returns true if authentication successful
    virtual bool verify_response(const std::vector<U8>& response) = 0;
    
    // Client side: Process server challenge and generate response
    // Returns the response to send, or empty vector if no response needed
    virtual std::vector<U8> process_challenge(const std::vector<U8>& challenge) = 0;
};

// None security type - no authentication
class SecurityNone : public SecurityHandler {
public:
    SecurityType get_type() const override;
    std::vector<U8> generate_challenge() override;
    bool verify_response(const std::vector<U8>& response) override;
    std::vector<U8> process_challenge(const std::vector<U8>& challenge) override;
};

// VNC Authentication - DES encryption with password
class SecurityVNCAuth : public SecurityHandler {
public:
    // Constructor for server side - provide password to verify against
    explicit SecurityVNCAuth(const std::string& password);
    
    // Constructor for client side - provide password to authenticate with
    explicit SecurityVNCAuth(const std::string& password, bool is_client);
    
    SecurityType get_type() const override;
    std::vector<U8> generate_challenge() override;
    bool verify_response(const std::vector<U8>& response) override;
    std::vector<U8> process_challenge(const std::vector<U8>& challenge) override;
    
private:
    std::string password_;
    std::vector<U8> challenge_;
    bool is_client_;
    
    // DES encryption function
    // Encrypts challenge with password
    std::vector<U8> des_encrypt(const std::vector<U8>& data, const std::string& key);
};

// Factory function to create security handler by type
std::unique_ptr<SecurityHandler> create_security_handler(SecurityType type, const std::string& password = "");

}

#endif
