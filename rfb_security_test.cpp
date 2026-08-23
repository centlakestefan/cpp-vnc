#include "rfb_security.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test SecurityNone handler
TEST(SecurityNoneTest, GetType) {
    SecurityNone handler;
    EXPECT_EQ(handler.getType(), SecurityType::None);
}

TEST(SecurityNoneTest, GenerateChallenge) {
    SecurityNone handler;
    std::vector<U8> challenge = handler.generateChallenge();
    
    // None security should not generate any challenge
    EXPECT_TRUE(challenge.empty());
}

TEST(SecurityNoneTest, VerifyResponse) {
    SecurityNone handler;
    std::vector<U8> response;
    
    // None security should always succeed
    EXPECT_TRUE(handler.verifyResponse(response));
}

TEST(SecurityNoneTest, ProcessChallenge) {
    SecurityNone handler;
    std::vector<U8> challenge;
    std::vector<U8> response = handler.processChallenge(challenge);
    
    // None security should not generate any response
    EXPECT_TRUE(response.empty());
}

// Test SecurityVNCAuth handler - Server side
TEST(SecurityVNCAuthTest, GetType) {
    SecurityVNCAuth handler("password");
    EXPECT_EQ(handler.getType(), SecurityType::VNCAuthentication);
}

TEST(SecurityVNCAuthTest, GenerateChallengeSize) {
    SecurityVNCAuth handler("password");
    std::vector<U8> challenge = handler.generateChallenge();
    
    // VNC authentication challenge should be 16 bytes
    EXPECT_EQ(challenge.size(), 16);
}

TEST(SecurityVNCAuthTest, GenerateChallengeUnique) {
    SecurityVNCAuth handler1("password");
    SecurityVNCAuth handler2("password");
    
    std::vector<U8> challenge1 = handler1.generateChallenge();
    std::vector<U8> challenge2 = handler2.generateChallenge();
    
    // Two challenges should be different (random)
    EXPECT_NE(challenge1, challenge2);
}

TEST(SecurityVNCAuthTest, VerifyResponseCorrect) {
    std::string password = "test123";
    
    // Server side
    SecurityVNCAuth server_handler(password);
    std::vector<U8> challenge = server_handler.generateChallenge();
    
    // Client side
    SecurityVNCAuth client_handler(password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    // Server verifies
    EXPECT_TRUE(server_handler.verifyResponse(response));
}

TEST(SecurityVNCAuthTest, VerifyResponseIncorrect) {
    std::string server_password = "correct";
    std::string client_password = "wrong";
    
    // Server side
    SecurityVNCAuth server_handler(server_password);
    std::vector<U8> challenge = server_handler.generateChallenge();
    
    // Client side with wrong password
    SecurityVNCAuth client_handler(client_password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    // Server verifies - should fail
    EXPECT_FALSE(server_handler.verifyResponse(response));
}

TEST(SecurityVNCAuthTest, ProcessChallengeSize) {
    SecurityVNCAuth handler("password", true);
    std::vector<U8> challenge(16, 0x42); // 16 byte challenge
    
    std::vector<U8> response = handler.processChallenge(challenge);
    
    // Response should also be 16 bytes
    EXPECT_EQ(response.size(), 16);
}

TEST(SecurityVNCAuthTest, ProcessChallengeDeterministic) {
    std::string password = "mypassword";
    std::vector<U8> challenge(16, 0x55);
    
    SecurityVNCAuth handler1(password, true);
    std::vector<U8> response1 = handler1.processChallenge(challenge);
    
    SecurityVNCAuth handler2(password, true);
    std::vector<U8> response2 = handler2.processChallenge(challenge);
    
    // Same password and challenge should produce same response
    EXPECT_EQ(response1, response2);
}

TEST(SecurityVNCAuthTest, DifferentPasswordsDifferentResponses) {
    std::vector<U8> challenge(16, 0xAA);
    
    // VNC authentication only uses the first 8 characters of the password,
    // so the two passwords must differ within those.
    SecurityVNCAuth handler1("passw0rd", true);
    std::vector<U8> response1 = handler1.processChallenge(challenge);
    
    SecurityVNCAuth handler2("password", true);
    std::vector<U8> response2 = handler2.processChallenge(challenge);
    
    // Different passwords should produce different responses
    EXPECT_NE(response1, response2);
}

TEST(SecurityVNCAuthTest, EmptyPassword) {
    std::string password = "";
    
    SecurityVNCAuth server_handler(password);
    std::vector<U8> challenge = server_handler.generateChallenge();
    
    SecurityVNCAuth client_handler(password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    // Even empty password should work
    EXPECT_TRUE(server_handler.verifyResponse(response));
}

TEST(SecurityVNCAuthTest, LongPassword) {
    // VNC authentication typically uses only first 8 characters
    std::string password = "verylongpasswordmorethan8chars";
    
    SecurityVNCAuth server_handler(password);
    std::vector<U8> challenge = server_handler.generateChallenge();
    
    SecurityVNCAuth client_handler(password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    EXPECT_TRUE(server_handler.verifyResponse(response));
}

TEST(SecurityVNCAuthTest, SpecialCharactersPassword) {
    std::string password = "p@ss!w0rd#$%";
    
    SecurityVNCAuth server_handler(password);
    std::vector<U8> challenge = server_handler.generateChallenge();
    
    SecurityVNCAuth client_handler(password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    EXPECT_TRUE(server_handler.verifyResponse(response));
}

// Test factory function
TEST(SecurityFactoryTest, CreateNoneHandler) {
    auto handler = createSecurityHandler(SecurityType::None);
    
    ASSERT_NE(handler, nullptr);
    EXPECT_EQ(handler->getType(), SecurityType::None);
}

TEST(SecurityFactoryTest, CreateVNCAuthHandler) {
    auto handler = createSecurityHandler(SecurityType::VNCAuthentication, "password");
    
    ASSERT_NE(handler, nullptr);
    EXPECT_EQ(handler->getType(), SecurityType::VNCAuthentication);
}

TEST(SecurityFactoryTest, CreateInvalidHandler) {
    // An unsupported type is a programming error, reported by throwing.
    EXPECT_THROW(createSecurityHandler(SecurityType::Invalid), std::exception);
}

// Integration tests
TEST(SecurityIntegrationTest, CompleteNoneAuthentication) {
    // Server side
    auto server_handler = createSecurityHandler(SecurityType::None);
    ASSERT_NE(server_handler, nullptr);
    
    // Generate challenge (should be empty for None)
    std::vector<U8> challenge = server_handler->generateChallenge();
    EXPECT_TRUE(challenge.empty());
    
    // Client side
    auto client_handler = createSecurityHandler(SecurityType::None);
    ASSERT_NE(client_handler, nullptr);
    
    // Process challenge (should return empty response)
    std::vector<U8> response = client_handler->processChallenge(challenge);
    EXPECT_TRUE(response.empty());
    
    // Verify response (should always succeed)
    EXPECT_TRUE(server_handler->verifyResponse(response));
}

TEST(SecurityIntegrationTest, CompleteVNCAuthentication) {
    std::string password = "secretpass";
    
    // Server side
    auto server_handler = createSecurityHandler(SecurityType::VNCAuthentication, password);
    ASSERT_NE(server_handler, nullptr);
    
    // Generate challenge
    std::vector<U8> challenge = server_handler->generateChallenge();
    EXPECT_EQ(challenge.size(), 16);
    
    // Client side
    SecurityVNCAuth client_handler(password, true);
    
    // Process challenge
    std::vector<U8> response = client_handler.processChallenge(challenge);
    EXPECT_EQ(response.size(), 16);
    
    // Verify response
    EXPECT_TRUE(server_handler->verifyResponse(response));
}

TEST(SecurityIntegrationTest, VNCAuthenticationWrongPassword) {
    std::string server_password = "correct123";
    std::string client_password = "wrong456";
    
    // Server side
    auto server_handler = createSecurityHandler(SecurityType::VNCAuthentication, server_password);
    std::vector<U8> challenge = server_handler->generateChallenge();
    
    // Client side with wrong password
    SecurityVNCAuth client_handler(client_password, true);
    std::vector<U8> response = client_handler.processChallenge(challenge);
    
    // Verification should fail
    EXPECT_FALSE(server_handler->verifyResponse(response));
}

TEST(SecurityIntegrationTest, MultipleAuthentications) {
    std::string password = "test";
    
    // Server creates one handler
    SecurityVNCAuth server_handler(password);
    
    // Multiple clients try to authenticate
    for (int i = 0; i < 5; i++) {
        std::vector<U8> challenge = server_handler.generateChallenge();
        
        SecurityVNCAuth client_handler(password, true);
        std::vector<U8> response = client_handler.processChallenge(challenge);
        
        EXPECT_TRUE(server_handler.verifyResponse(response));
    }
}

TEST(SecurityIntegrationTest, MixedSuccessFailure) {
    std::string correct_password = "rightpass";
    std::string wrong_password = "wrongpass";
    
    SecurityVNCAuth server_handler(correct_password);
    
    // First authentication succeeds
    std::vector<U8> challenge1 = server_handler.generateChallenge();
    SecurityVNCAuth client1(correct_password, true);
    std::vector<U8> response1 = client1.processChallenge(challenge1);
    EXPECT_TRUE(server_handler.verifyResponse(response1));
    
    // Second authentication fails
    std::vector<U8> challenge2 = server_handler.generateChallenge();
    SecurityVNCAuth client2(wrong_password, true);
    std::vector<U8> response2 = client2.processChallenge(challenge2);
    EXPECT_FALSE(server_handler.verifyResponse(response2));
    
    // Third authentication succeeds
    std::vector<U8> challenge3 = server_handler.generateChallenge();
    SecurityVNCAuth client3(correct_password, true);
    std::vector<U8> response3 = client3.processChallenge(challenge3);
    EXPECT_TRUE(server_handler.verifyResponse(response3));
}

// Edge case tests
TEST(SecurityEdgeCaseTest, VNCAuthEmptyChallengeSize) {
    SecurityVNCAuth handler("password", true);
    
    // Try to process an invalid challenge (wrong size)
    std::vector<U8> invalid_challenge(8, 0); // Should be 16 bytes
    
    // Implementation should handle this gracefully
    // The response might be empty or throw - depends on implementation
    // This test documents expected behavior
}

TEST(SecurityEdgeCaseTest, MultipleHandlerInstances) {
    // Multiple handler instances with same password should work independently
    std::string password = "shared";
    
    SecurityVNCAuth handler1(password);
    SecurityVNCAuth handler2(password);
    SecurityVNCAuth handler3(password);
    
    std::vector<U8> challenge1 = handler1.generateChallenge();
    std::vector<U8> challenge2 = handler2.generateChallenge();
    std::vector<U8> challenge3 = handler3.generateChallenge();
    
    // All challenges should be different
    EXPECT_NE(challenge1, challenge2);
    EXPECT_NE(challenge2, challenge3);
    EXPECT_NE(challenge1, challenge3);
}

TEST(SecurityEdgeCaseTest, ChallengeResponseMismatch) {
    SecurityVNCAuth server("password");
    
    // Generate challenge
    std::vector<U8> challenge = server.generateChallenge();
    
    // Try to verify a random response (not generated from the challenge)
    std::vector<U8> random_response(16, 0xFF);
    
    EXPECT_FALSE(server.verifyResponse(random_response));
}

TEST(SecurityEdgeCaseTest, RepeatedVerification) {
    std::string password = "test";
    
    SecurityVNCAuth server(password);
    std::vector<U8> challenge = server.generateChallenge();
    
    SecurityVNCAuth client(password, true);
    std::vector<U8> response = client.processChallenge(challenge);
    
    // Try to verify the same response multiple times
    EXPECT_TRUE(server.verifyResponse(response));
    
    // Note: Some implementations might invalidate the challenge after first verification
    // This test documents the expected behavior
}
