#include "rfb_encoding_manager.hpp"
#include "rfb_encoding_raw.hpp"
#include "rfb_encoding_copyrect.hpp"
#include "rfb_encoding_rre.hpp"
#include "rfb_encoding_hextile.hpp"
#include "rfb_encoding_trle.hpp"
#include "rfb_encoding_zrle.hpp"
#include "rfb_pseudo_encodings.hpp"
#include <stdexcept>

namespace rfb {

EncodingManager& EncodingManager::instance() {
    static EncodingManager instance;
    return instance;
}

EncodingManager::EncodingManager() {
    initialize_default_encodings();
}

void EncodingManager::initialize_default_encodings() {
    // Register Raw encoding (mandatory - type 0)
    register_encoding(EncodingType::Raw, "Raw", encode_raw, decode_raw);
    
    // Register CopyRect encoding (type 1)
    // CopyRect has a different signature, so we need wrapper lambdas
    // Note: CopyRect doesn't use pixel data, but we provide the interface for consistency
    register_encoding(EncodingType::CopyRect, "CopyRect",
        [](const std::vector<U32>& pixels, U16 width, U16 height, const PixelFormat& format) -> std::vector<U8> {
            // CopyRect encoding doesn't use pixel data
            // In practice, this would be called with src coordinates
            // For the manager interface, we return empty data
            // Real usage requires special handling by the caller
            return std::vector<U8>();
        },
        [](const std::vector<U8>& data, U16 width, U16 height, const PixelFormat& format) -> std::vector<U32> {
            // CopyRect decoding doesn't produce pixels
            // It indicates a copy operation instead
            // Real usage requires special handling by the caller
            return std::vector<U32>();
        }
    );
    
    // Register RRE encoding (type 2)
    register_encoding(EncodingType::RRE, "RRE", encode_rre, decode_rre);
    
    // Register Hextile encoding (type 5)
    register_encoding(EncodingType::Hextile, "Hextile", encode_hextile, decode_hextile);
    
    // Register TRLE encoding (type 15)
    register_encoding(EncodingType::TRLE, "TRLE", encode_trle, decode_trle);
    
    // Register ZRLE encoding (type 16)
    register_encoding(EncodingType::ZRLE, "ZRLE", encode_zrle, decode_zrle);
    
    // Register Cursor pseudo-encoding (type -239)
    register_encoding(EncodingType::CursorPseudo, "Cursor",
        [](const std::vector<U32>& pixels, U16 width, U16 height, const PixelFormat& format) -> std::vector<U8> {
            return encode_cursor(pixels, width, height, format);
        },
        [](const std::vector<U8>& data, U16 width, U16 height, const PixelFormat& format) -> std::vector<U32> {
            std::vector<U32> cursor_pixels;
            std::vector<U8> bitmask;
            decode_cursor(data, width, height, format, cursor_pixels, bitmask);
            return cursor_pixels;
        },
        true  // is_pseudo
    );
    
    // Register DesktopSize pseudo-encoding (type -223)
    // DesktopSize has no data, so we provide empty implementations
    register_encoding(EncodingType::DesktopSizePseudo, "DesktopSize",
        [](const std::vector<U32>& pixels, U16 width, U16 height, const PixelFormat& format) -> std::vector<U8> {
            // DesktopSize has no encoding data
            return std::vector<U8>();
        },
        [](const std::vector<U8>& data, U16 width, U16 height, const PixelFormat& format) -> std::vector<U32> {
            // DesktopSize has no pixel data
            return std::vector<U32>();
        },
        true  // is_pseudo
    );
}

void EncodingManager::register_encoding(EncodingType type, const char* name,
                                       EncoderFunc encoder, DecoderFunc decoder,
                                       bool is_pseudo) {
    EncodingInfo info;
    info.type = type;
    info.name = name;
    info.encoder = encoder;
    info.decoder = decoder;
    info.is_pseudo = is_pseudo;
    
    encodings_[type] = info;
}

bool EncodingManager::is_supported(EncodingType type) const {
    return encodings_.find(type) != encodings_.end();
}

bool EncodingManager::is_pseudo_encoding(EncodingType type) const {
    auto it = encodings_.find(type);
    if (it == encodings_.end()) {
        return false;
    }
    return it->second.is_pseudo;
}

const char* EncodingManager::get_encoding_name(EncodingType type) const {
    auto it = encodings_.find(type);
    if (it == encodings_.end()) {
        return "Unknown";
    }
    return it->second.name;
}

std::vector<U8> EncodingManager::encode(const std::vector<U32>& pixels, U16 width, U16 height,
                                       const PixelFormat& format, EncodingType type) {
    auto it = encodings_.find(type);
    if (it == encodings_.end()) {
        throw std::runtime_error("Encoding not supported");
    }
    
    if (!it->second.encoder) {
        throw std::runtime_error("Encoder not available for this encoding");
    }
    
    return it->second.encoder(pixels, width, height, format);
}

std::vector<U32> EncodingManager::decode(const std::vector<U8>& data, U16 width, U16 height,
                                        const PixelFormat& format, EncodingType type) {
    auto it = encodings_.find(type);
    if (it == encodings_.end()) {
        throw std::runtime_error("Encoding not supported");
    }
    
    if (!it->second.decoder) {
        throw std::runtime_error("Decoder not available for this encoding");
    }
    
    return it->second.decoder(data, width, height, format);
}

EncodingType EncodingManager::select_encoding(const std::vector<S32>& client_encodings) const {
    // Iterate through client's preferred encodings in order
    for (S32 encoding_value : client_encodings) {
        EncodingType type = static_cast<EncodingType>(encoding_value);
        
        // Skip pseudo-encodings when selecting data encodings
        if (is_pseudo_encoding(type)) {
            continue;
        }
        
        // Check if we support this encoding
        if (is_supported(type)) {
            return type;
        }
    }
    
    // Default to Raw encoding (mandatory, always supported)
    return EncodingType::Raw;
}

std::vector<EncodingType> EncodingManager::get_supported_encodings() const {
    std::vector<EncodingType> result;
    for (const auto& pair : encodings_) {
        if (!pair.second.is_pseudo) {
            result.push_back(pair.first);
        }
    }
    return result;
}

std::vector<EncodingType> EncodingManager::get_supported_pseudo_encodings() const {
    std::vector<EncodingType> result;
    for (const auto& pair : encodings_) {
        if (pair.second.is_pseudo) {
            result.push_back(pair.first);
        }
    }
    return result;
}

}
