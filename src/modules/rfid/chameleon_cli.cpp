/**
 * @file chameleon_cli.cpp
 * @brief Frame codec for the Chameleon Ultra BLE CLI protocol.
 */

#include "chameleon_cli.h"

namespace ChameleonCli {

uint8_t lrc(const uint8_t *data, size_t length) {
    uint8_t sum = 0;
    for (size_t i = 0; i < length; i++) sum += data[i];
    return (uint8_t)(0x100 - (sum & 0xFF));
}

std::vector<uint8_t> buildFrame(uint16_t command, const uint8_t *data, size_t length) {
    std::vector<uint8_t> frame;
    frame.reserve(FRAME_HEADER_LEN + length + FRAME_CRC_LEN);

    frame.push_back(FRAME_MAGIC_0);
    frame.push_back(FRAME_MAGIC_1);
    frame.push_back((command >> 8) & 0xFF);
    frame.push_back(command & 0xFF);
    frame.push_back((length >> 24) & 0xFF);
    frame.push_back((length >> 16) & 0xFF);
    frame.push_back((length >> 8) & 0xFF);
    frame.push_back(length & 0xFF);
    frame.push_back(lrc(&frame[2], 6)); // LRC over cmd + len fields

    if (data && length > 0) {
        frame.insert(frame.end(), data, data + length);
        frame.push_back(lrc(data, length));
    } else {
        frame.push_back(lrc(nullptr, 0));
    }

    return frame;
}

Response parseFrame(const uint8_t *raw, size_t length) {
    Response rsp;

    if (!raw || length < FRAME_HEADER_LEN + 1) return rsp;
    if (raw[0] != FRAME_MAGIC_0 || raw[1] != FRAME_MAGIC_1) return rsp;

    // Validate header LRC first
    if (raw[8] != lrc(&raw[2], 6)) return rsp;

    rsp.command = ((uint16_t)raw[2] << 8) | raw[3];

    // The notification payload carries: status(be16) + cmd_echo(be16) + len(be32) + data
    if (length >= FRAME_HEADER_LEN + 2) {
        rsp.status = ((uint16_t)raw[9] << 8) | raw[10];
        rsp.ok = true;
    }

    if (length > FRAME_HEADER_LEN + 8) {
        size_t dataLen = length - (FRAME_HEADER_LEN + 8);
        rsp.data.assign(raw + FRAME_HEADER_LEN + 8, raw + FRAME_HEADER_LEN + 8 + dataLen);
    }

    return rsp;
}

String bytesToHexSpaced(const uint8_t *data, size_t length) {
    String out;
    for (size_t i = 0; i < length; i++) {
        if (i) out += " ";
        if (data[i] < 0x10) out += "0";
        out += String(data[i], HEX);
    }
    out.toUpperCase();
    return out;
}

std::vector<uint8_t> hexToBytes(const String &hex) {
    std::vector<uint8_t> bytes;
    String clean = hex;
    clean.trim();
    clean.replace(" ", "");
    for (size_t i = 0; i + 1 < clean.length(); i += 2) {
        bytes.push_back((uint8_t)strtoul(clean.substring(i, i + 2).c_str(), NULL, 16));
    }
    return bytes;
}

} // namespace ChameleonCli
