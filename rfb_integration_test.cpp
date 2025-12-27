#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <memory>
#include "rfb_server.hpp"
#include "rfb_client.hpp"
#include "rfb_framebuffer.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_types.hpp"

using namespace rfb;

// Test fixture for integration tests
class RFBIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Use a unique display number for each test to avoid port conflicts
        static std::atomic<U16> display_counter{10};
        display_ = display_counter++;
        
        server_ = std::make_unique<Server>();
        client_ = std::make_unique<Client>();
    }
    
    void TearDown() override {
        if (client_ && client_->is_connected()) {
            client_->disconnect();
        }
        if (server_ && server_->is_running()) {
            server_->stop();
        }
        
        // Give time for resources to be released
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Helper to setup a basic server
    void setup_server(const std::string& password = "", U16 width = 800, U16 height = 600) {
        PixelFormat pf = pixel_format_rgb888();
        server_->set_framebuffer_size(width, height);
        server_->set_pixel_format(pf);
        server_->set_name("Test Server");
        if (!password.empty()) {
            server_->set_password(password);
        }
    }
    
    // Helper to start server in a thread
    void start_server_thread() {
        server_thread_ = std::thread([this]() {
            try {
                server_->start(display_);
                while (server_->is_running()) {
                    server_->accept_client();
                    server_->process_messages();
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            } catch (const std::exception& e) {
                server_error_ = e.what();
            }
        });
        
        // Give server time to start
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Helper to connect client
    void connect_client(const std::string& password = "") {
        client_->connect("localhost", display_, password);
        
        // Process initial messages
        for (int i = 0; i < 10 && !client_connected_; ++i) {
            client_->process_message();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    
    U16 display_;
    std::unique_ptr<Server> server_;
    std::unique_ptr<Client> client_;
    std::thread server_thread_;
    std::string server_error_;
    std::atomic<bool> client_connected_{false};
};

// Test 1: Basic connection and handshake without authentication
TEST_F(RFBIntegrationTest, BasicConnectionNoAuth) {
    setup_server();
    
    bool client_connected = false;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        client_connected = true;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    bool connection_established = false;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        connection_established = true;
        EXPECT_EQ(init.framebuffer_width, 800);
        EXPECT_EQ(init.framebuffer_height, 600);
        EXPECT_EQ(init.name, "Test Server");
    };
    client_->set_callbacks(client_callbacks);
    
    EXPECT_NO_THROW(connect_client());
    
    // Wait for callbacks
    for (int i = 0; i < 50 && (!client_connected || !connection_established); ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(client_connected);
    EXPECT_TRUE(connection_established);
    EXPECT_TRUE(client_->is_connected());
}

// Test 2: Connection with VNC authentication
TEST_F(RFBIntegrationTest, ConnectionWithVNCAuth) {
    const std::string password = "testpass";
    setup_server(password);
    
    bool client_connected = false;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        client_connected = true;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    bool connection_established = false;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        connection_established = true;
    };
    client_->set_callbacks(client_callbacks);
    
    EXPECT_NO_THROW(connect_client(password));
    
    // Wait for callbacks
    for (int i = 0; i < 50 && (!client_connected || !connection_established); ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(client_connected);
    EXPECT_TRUE(connection_established);
}

// Test 3: Failed authentication with wrong password
TEST_F(RFBIntegrationTest, FailedAuthentication) {
    setup_server("correct_password");
    
    ServerCallbacks server_callbacks;
    server_callbacks.on_error = [](const std::string& error) {
        // Error expected
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    bool error_occurred = false;
    client_callbacks.on_error = [&](const std::string& error) {
        error_occurred = true;
    };
    client_->set_callbacks(client_callbacks);
    
    EXPECT_THROW(connect_client("wrong_password"), std::exception);
    
    EXPECT_FALSE(client_->is_connected());
}

// Test 4: Set pixel format message
TEST_F(RFBIntegrationTest, SetPixelFormat) {
    setup_server();
    
    bool pixel_format_changed = false;
    PixelFormat received_format;
    ServerCallbacks server_callbacks;
    server_callbacks.on_set_pixel_format = [&](ServerSession* session, const PixelFormat& pf) {
        pixel_format_changed = true;
        received_format = pf;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send set pixel format
    PixelFormat new_format = pixel_format_rgb565();
    client_->set_pixel_format(new_format);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !pixel_format_changed; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(pixel_format_changed);
    EXPECT_EQ(received_format.bits_per_pixel, new_format.bits_per_pixel);
    EXPECT_EQ(received_format.depth, new_format.depth);
}

// Test 5: Set encodings message
TEST_F(RFBIntegrationTest, SetEncodings) {
    setup_server();
    
    bool encodings_changed = false;
    std::vector<S32> received_encodings;
    ServerCallbacks server_callbacks;
    server_callbacks.on_set_encodings = [&](ServerSession* session, const std::vector<S32>& encodings) {
        encodings_changed = true;
        received_encodings = encodings;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send set encodings
    std::vector<S32> encodings = {
        static_cast<S32>(EncodingType::Raw),
        static_cast<S32>(EncodingType::CopyRect),
        static_cast<S32>(EncodingType::RRE),
        static_cast<S32>(EncodingType::Hextile)
    };
    client_->set_encodings(encodings);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !encodings_changed; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(encodings_changed);
    EXPECT_EQ(received_encodings.size(), encodings.size());
    for (size_t i = 0; i < encodings.size(); ++i) {
        EXPECT_EQ(received_encodings[i], encodings[i]);
    }
}

// Test 6: Framebuffer update request and response
TEST_F(RFBIntegrationTest, FramebufferUpdateRequest) {
    setup_server();
    
    // Setup framebuffer with test data
    Framebuffer fb;
    PixelFormat pf = pixel_format_rgb888();
    fb.initialize(800, 600, pf);
    fb.fill_rectangle(0, 0, 800, 600, 0xFF0000); // Red background
    fb.mark_all_dirty();
    
    bool update_requested = false;
    ServerCallbacks server_callbacks;
    server_callbacks.on_framebuffer_update_request = [&](ServerSession* session, 
                                                           U16 x, U16 y, 
                                                           U16 width, U16 height, 
                                                           bool incremental) {
        update_requested = true;
        
        // Create simple framebuffer update
        FramebufferUpdateMsg update_msg;
        RectangleHeader rect;
        rect.x_position = x;
        rect.y_position = y;
        rect.width = std::min(width, static_cast<U16>(100)); // Small region for test
        rect.height = std::min(height, static_cast<U16>(100));
        rect.encoding_type = static_cast<S32>(EncodingType::Raw);
        
        // Fill with test data (red pixels)
        size_t pixel_count = rect.width * rect.height;
        rect.pixel_data.resize(pixel_count * 4);
        for (size_t i = 0; i < pixel_count; ++i) {
            rect.pixel_data[i * 4 + 0] = 0x00; // B
            rect.pixel_data[i * 4 + 1] = 0x00; // G
            rect.pixel_data[i * 4 + 2] = 0xFF; // R
            rect.pixel_data[i * 4 + 3] = 0x00; // padding
        }
        
        update_msg.rectangles.push_back(rect);
        session->send_framebuffer_update(update_msg);
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    bool update_received = false;
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_callbacks.on_framebuffer_update = [&](const FramebufferUpdateMsg& msg) {
        update_received = true;
        EXPECT_GT(msg.rectangles.size(), 0);
        if (msg.rectangles.size() > 0) {
            const auto& rect = msg.rectangles[0];
            EXPECT_EQ(rect.encoding_type, static_cast<S32>(EncodingType::Raw));
            EXPECT_GT(rect.pixel_data.size(), 0);
        }
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Request framebuffer update
    client_->request_framebuffer_update(0, 0, 800, 600, false);
    
    // Wait for request and response
    for (int i = 0; i < 100 && (!update_requested || !update_received); ++i) {
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(update_requested);
    EXPECT_TRUE(update_received);
}

// Test 7: Key event handling
TEST_F(RFBIntegrationTest, KeyEvent) {
    setup_server();
    
    bool key_received = false;
    U32 received_key = 0;
    bool received_down = false;
    ServerCallbacks server_callbacks;
    server_callbacks.on_key_event = [&](ServerSession* session, U32 key, bool down) {
        key_received = true;
        received_key = key;
        received_down = down;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send key event (key code for 'A' pressed)
    const U32 test_key = 0x41;
    client_->send_key_event(test_key, true);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !key_received; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(key_received);
    EXPECT_EQ(received_key, test_key);
    EXPECT_TRUE(received_down);
}

// Test 8: Pointer event handling
TEST_F(RFBIntegrationTest, PointerEvent) {
    setup_server();
    
    bool pointer_received = false;
    U8 received_button_mask = 0;
    U16 received_x = 0;
    U16 received_y = 0;
    ServerCallbacks server_callbacks;
    server_callbacks.on_pointer_event = [&](ServerSession* session, U8 button_mask, U16 x, U16 y) {
        pointer_received = true;
        received_button_mask = button_mask;
        received_x = x;
        received_y = y;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send pointer event (left button at position 100, 200)
    const U8 test_button_mask = 0x01;
    const U16 test_x = 100;
    const U16 test_y = 200;
    client_->send_pointer_event(test_button_mask, test_x, test_y);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !pointer_received; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(pointer_received);
    EXPECT_EQ(received_button_mask, test_button_mask);
    EXPECT_EQ(received_x, test_x);
    EXPECT_EQ(received_y, test_y);
}

// Test 9: Client cut text handling
TEST_F(RFBIntegrationTest, ClientCutText) {
    setup_server();
    
    bool text_received = false;
    std::string received_text;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_cut_text = [&](ServerSession* session, const std::string& text) {
        text_received = true;
        received_text = text;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send cut text
    const std::string test_text = "Hello, VNC!";
    client_->send_cut_text(test_text);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !text_received; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(text_received);
    EXPECT_EQ(received_text, test_text);
}

// Test 10: Server cut text to client
TEST_F(RFBIntegrationTest, ServerCutText) {
    setup_server();
    
    ServerSession* active_session = nullptr;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        active_session = session;
        client_connected_ = true;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    bool text_received = false;
    std::string received_text;
    ClientCallbacks client_callbacks;
    client_callbacks.on_server_cut_text = [&](const std::string& text) {
        text_received = true;
        received_text = text;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    ASSERT_NE(active_session, nullptr);
    
    // Send cut text from server
    const std::string test_text = "Server clipboard";
    active_session->send_cut_text(test_text);
    
    // Wait for message processing
    for (int i = 0; i < 50 && !text_received; ++i) {
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(text_received);
    EXPECT_EQ(received_text, test_text);
}

// Test 11: Bell message
TEST_F(RFBIntegrationTest, BellMessage) {
    setup_server();
    
    ServerSession* active_session = nullptr;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        active_session = session;
        client_connected_ = true;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    bool bell_received = false;
    ClientCallbacks client_callbacks;
    client_callbacks.on_bell = [&]() {
        bell_received = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    ASSERT_NE(active_session, nullptr);
    
    // Send bell
    active_session->send_bell();
    
    // Wait for message processing
    for (int i = 0; i < 50 && !bell_received; ++i) {
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(bell_received);
}

// Test 12: Multiple clients connecting
TEST_F(RFBIntegrationTest, MultipleClients) {
    setup_server();
    
    std::atomic<int> client_count{0};
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        client_count++;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    // Create multiple clients
    const int num_clients = 3;
    std::vector<std::unique_ptr<Client>> clients;
    std::vector<std::atomic<bool>> connected_flags(num_clients);
    
    for (int i = 0; i < num_clients; ++i) {
        clients.push_back(std::make_unique<Client>());
        
        ClientCallbacks callbacks;
        callbacks.on_connected = [&connected_flags, i](const ServerInit& init) {
            connected_flags[i] = true;
        };
        clients[i]->set_callbacks(callbacks);
        
        clients[i]->connect("localhost", display_, "");
    }
    
    // Wait for all clients to connect
    for (int i = 0; i < 100; ++i) {
        server_->accept_client();
        server_->process_messages();
        
        for (auto& client : clients) {
            client->process_message();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Check all clients connected
    EXPECT_EQ(client_count.load(), num_clients);
    for (int i = 0; i < num_clients; ++i) {
        EXPECT_TRUE(connected_flags[i].load());
    }
    
    // Verify server has correct session count
    EXPECT_EQ(server_->sessions().size(), num_clients);
    
    // Disconnect all clients
    for (auto& client : clients) {
        client->disconnect();
    }
}

// Test 13: Client disconnection
TEST_F(RFBIntegrationTest, ClientDisconnection) {
    setup_server();
    
    bool client_disconnected = false;
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        client_connected_ = true;
    };
    server_callbacks.on_client_disconnected = [&](ServerSession* session) {
        client_disconnected = true;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(client_connected_);
    
    // Disconnect client
    client_->disconnect();
    
    // Wait for disconnection to be detected
    for (int i = 0; i < 50 && !client_disconnected; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_FALSE(client_->is_connected());
    EXPECT_TRUE(client_disconnected);
}

// Test 14: Server broadcast to multiple clients
TEST_F(RFBIntegrationTest, ServerBroadcast) {
    setup_server();
    
    ServerCallbacks server_callbacks;
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    // Create multiple clients
    const int num_clients = 3;
    std::vector<std::unique_ptr<Client>> clients;
    std::vector<std::atomic<bool>> bell_received(num_clients);
    
    for (int i = 0; i < num_clients; ++i) {
        clients.push_back(std::make_unique<Client>());
        
        ClientCallbacks callbacks;
        callbacks.on_bell = [&bell_received, i]() {
            bell_received[i] = true;
        };
        clients[i]->set_callbacks(callbacks);
        
        clients[i]->connect("localhost", display_, "");
    }
    
    // Wait for all clients to connect
    for (int i = 0; i < 100; ++i) {
        server_->accept_client();
        server_->process_messages();
        
        for (auto& client : clients) {
            client->process_message();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Broadcast bell to all clients
    server_->broadcast_bell();
    
    // Wait for all clients to receive bell
    for (int i = 0; i < 100; ++i) {
        for (auto& client : clients) {
            client->process_message();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Verify all clients received bell
    for (int i = 0; i < num_clients; ++i) {
        EXPECT_TRUE(bell_received[i].load());
    }
    
    // Disconnect all clients
    for (auto& client : clients) {
        client->disconnect();
    }
}

// Test 15: Error handling - invalid port
TEST_F(RFBIntegrationTest, ErrorHandlingInvalidConnection) {
    Client test_client;
    
    bool error_occurred = false;
    ClientCallbacks callbacks;
    callbacks.on_error = [&](const std::string& error) {
        error_occurred = true;
    };
    test_client.set_callbacks(callbacks);
    
    // Try to connect to a port that's not listening
    EXPECT_THROW(test_client.connect("localhost", 9999, ""), std::exception);
    
    EXPECT_FALSE(test_client.is_connected());
}

// Test 16: Incremental vs non-incremental framebuffer updates
TEST_F(RFBIntegrationTest, IncrementalVsNonIncrementalUpdates) {
    setup_server();
    
    int incremental_count = 0;
    int non_incremental_count = 0;
    ServerCallbacks server_callbacks;
    server_callbacks.on_framebuffer_update_request = [&](ServerSession* session, 
                                                           U16 x, U16 y, 
                                                           U16 width, U16 height, 
                                                           bool incremental) {
        if (incremental) {
            incremental_count++;
        } else {
            non_incremental_count++;
        }
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        client_connected_ = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !client_connected_; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Send non-incremental update request
    client_->request_framebuffer_update(0, 0, 800, 600, false);
    
    // Wait for processing
    for (int i = 0; i < 50; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(non_incremental_count, 1);
    EXPECT_EQ(incremental_count, 0);
    
    // Send incremental update request
    client_->request_framebuffer_update(0, 0, 800, 600, true);
    
    // Wait for processing
    for (int i = 0; i < 50; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(non_incremental_count, 1);
    EXPECT_EQ(incremental_count, 1);
}

// Test 17: Different framebuffer sizes
TEST_F(RFBIntegrationTest, DifferentFramebufferSizes) {
    const U16 custom_width = 1024;
    const U16 custom_height = 768;
    setup_server("", custom_width, custom_height);
    
    ServerCallbacks server_callbacks;
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    bool connected = false;
    U16 received_width = 0;
    U16 received_height = 0;
    ClientCallbacks client_callbacks;
    client_callbacks.on_connected = [&](const ServerInit& init) {
        connected = true;
        received_width = init.framebuffer_width;
        received_height = init.framebuffer_height;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50 && !connected; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_TRUE(connected);
    EXPECT_EQ(received_width, custom_width);
    EXPECT_EQ(received_height, custom_height);
}

// Test 18: Rapid connect/disconnect cycles
TEST_F(RFBIntegrationTest, RapidConnectDisconnect) {
    setup_server();
    
    std::atomic<int> connect_count{0};
    std::atomic<int> disconnect_count{0};
    ServerCallbacks server_callbacks;
    server_callbacks.on_client_connected = [&](ServerSession* session) {
        connect_count++;
    };
    server_callbacks.on_client_disconnected = [&](ServerSession* session) {
        disconnect_count++;
    };
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    // Perform multiple rapid connect/disconnect cycles
    const int num_cycles = 5;
    for (int i = 0; i < num_cycles; ++i) {
        Client temp_client;
        ClientCallbacks callbacks;
        temp_client.set_callbacks(callbacks);
        
        temp_client.connect("localhost", display_, "");
        
        // Give time for connection
        for (int j = 0; j < 20; ++j) {
            server_->accept_client();
            server_->process_messages();
            temp_client.process_message();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        temp_client.disconnect();
        
        // Give time for disconnection
        for (int j = 0; j < 20; ++j) {
            server_->process_messages();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    
    EXPECT_EQ(connect_count.load(), num_cycles);
    EXPECT_EQ(disconnect_count.load(), num_cycles);
}

// Test 19: Server shutdown while clients connected
TEST_F(RFBIntegrationTest, ServerShutdownWithClients) {
    setup_server();
    
    ServerCallbacks server_callbacks;
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    // Connect client
    ClientCallbacks client_callbacks;
    bool disconnected = false;
    client_callbacks.on_disconnected = [&]() {
        disconnected = true;
    };
    client_->set_callbacks(client_callbacks);
    
    connect_client();
    
    // Wait for connection
    for (int i = 0; i < 50; ++i) {
        server_->accept_client();
        server_->process_messages();
        client_->process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Stop server
    server_->stop();
    
    // Wait for client to detect disconnection
    for (int i = 0; i < 50; ++i) {
        try {
            client_->process_message();
        } catch (...) {
            // Exception expected when server closes
            disconnected = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Wait for server thread to finish
    if (server_thread_.joinable()) {
        server_thread_.join();
    }
}

// Test 20: Session management and cleanup
TEST_F(RFBIntegrationTest, SessionManagement) {
    setup_server();
    
    ServerCallbacks server_callbacks;
    server_->set_callbacks(server_callbacks);
    
    start_server_thread();
    
    // Connect first client
    Client client1;
    ClientCallbacks callbacks1;
    client1.set_callbacks(callbacks1);
    client1.connect("localhost", display_, "");
    
    // Wait for connection
    for (int i = 0; i < 50; ++i) {
        server_->accept_client();
        server_->process_messages();
        client1.process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(server_->sessions().size(), 1);
    
    // Connect second client
    Client client2;
    ClientCallbacks callbacks2;
    client2.set_callbacks(callbacks2);
    client2.connect("localhost", display_, "");
    
    // Wait for connection
    for (int i = 0; i < 50; ++i) {
        server_->accept_client();
        server_->process_messages();
        client2.process_message();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(server_->sessions().size(), 2);
    
    // Disconnect first client
    client1.disconnect();
    
    // Wait for cleanup
    for (int i = 0; i < 50; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(server_->sessions().size(), 1);
    
    // Disconnect second client
    client2.disconnect();
    
    // Wait for cleanup
    for (int i = 0; i < 50; ++i) {
        server_->process_messages();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    EXPECT_EQ(server_->sessions().size(), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
