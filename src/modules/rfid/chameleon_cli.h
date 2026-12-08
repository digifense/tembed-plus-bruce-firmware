/**
 * @file chameleon_cli.h
 * @brief Low-level Chameleon Ultra CLI protocol helpers (frame codec).
 *
 * The Chameleon Ultra firmware exposes a Nordic-UART-like service over BLE:
 *   Service : 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
 *   TX char : 6E400002-B5A3-F393-E0A9-E50E24DCCA9E (APP -> CU, write)
 *   RX char : 6E400003-B5A3-F393-E0A9-E50E24DCCA9E (CU -> APP, notify)
 *
 * Wire format of every command/response frame:
 *   [0]=0x11 [1]=0xEF [2..3]=command(be16) [4..7]=data_len(be32)
 *   [8]=LRC over bytes 2..7 [9..]=payload [last]=LRC over payload
 * Response payload re-parsed:
 *   [0..1]=status(be16) [2..3]=cmd_echo(be16) [4..7]=data_len(be32) [8..]=data
 *
 * These helpers mirror the official ChameleonUltra GUI / iChameleon app
 * protocol so commands not implemented by the ESP-ChameleonUltra library
 * (device info, slots, detection counts, tag detection settings, ...) can be
 * used directly from Bruce.
 */

#ifndef __CHAMELEON_CLI_H__
#define __CHAMELEON_CLI_H__

#include <Arduino.h>
#include <vector>

namespace ChameleonCli {

// Frame constants
constexpr uint8_t FRAME_MAGIC_0 = 0x11;
constexpr uint8_t FRAME_MAGIC_1 = 0xEF;
constexpr size_t FRAME_HEADER_LEN = 9;   // magic(2) + cmd(2) + len(4) + lrc1(1)
constexpr size_t FRAME_CRC_LEN = 1;      // trailing LRC over payload

// Well known BLE UUIDs of the Chameleon Ultra
constexpr const char *SERVICE_UUID = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
constexpr const char *CHAR_TX_UUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"; // write
constexpr const char *CHAR_RX_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"; // notify

// Command IDs (from ChameleonUltra firmware cli_commands_defs.h)
enum Command : uint16_t {
    GET_APP_VERSION           = 1000,
    CHANGE_DEVICE_MODE        = 1001,
    GET_DEVICE_MODE           = 1002,
    SET_ACTIVE_SLOT           = 1003,
    SET_SLOT_TAG_TYPE         = 1004,
    SET_SLOT_DATA_DEFAULT     = 1005,
    SET_SLOT_ENABLE           = 1006,
    SET_SLOT_TAG_NICK         = 1007,
    GET_SLOT_TAG_NICK         = 1008,
    SLOT_DATA_CONFIG_SAVE     = 1009,
    ENTER_BOOTLOADER          = 1010,
    GET_DEVICE_CHIP_ID        = 1011,
    GET_DEVICE_ADDRESS        = 1012,
    SAVE_SETTINGS             = 1013,
    RESET_SETTINGS            = 1014,
    SET_ANIMATION_MODE        = 1015,
    GET_ANIMATION_MODE        = 1016,
    GET_GIT_VERSION           = 1017,
    GET_ACTIVE_SLOT           = 1018,
    GET_SLOT_INFO             = 1019,
    WIPE_FDS                  = 1020,
    DELETE_SLOT_TAG_NICK      = 1021,
    GET_ENABLED_SLOTS         = 1023,
    DELETE_SLOT_SENSE_TYPE    = 1024,
    GET_BATTERY_INFO          = 1025,
    GET_BUTTON_PRESS_CONFIG   = 1026,
    SET_BUTTON_PRESS_CONFIG   = 1027,
    GET_LONG_BUTTON_PRESS_CONFIG = 1028,
    SET_LONG_BUTTON_PRESS_CONFIG = 1029,
    SET_BLE_PAIRING_KEY       = 1030,
    GET_BLE_PAIRING_KEY       = 1031,
    DELETE_ALL_BLE_BONDS      = 1032,
    GET_DEVICE_MODEL          = 1033,
    GET_DEVICE_SETTINGS       = 1034,
    GET_DEVICE_CAPABILITIES   = 1035,
    GET_BLE_PAIRING_ENABLE    = 1036,
    SET_BLE_PAIRING_ENABLE    = 1037,

    HF14A_SCAN                = 2000,
    MF1_DETECT_SUPPORT        = 2001,
    MF1_DETECT_PRNG           = 2002,
    MF1_STATIC_NESTED_ACQUIRE = 2003,
    MF1_DARKSIDE_ACQUIRE      = 2004,
    MF1_DETECT_NT_DIST        = 2005,
    MF1_NESTED_ACQUIRE        = 2006,
    MF1_AUTH_ONE_KEY_BLOCK    = 2007,
    MF1_READ_ONE_BLOCK        = 2008,
    MF1_WRITE_ONE_BLOCK       = 2009,
    HF14A_RAW                 = 2010,
    MF1_MANIPULATE_VALUE_BLOCK= 2011,
    MF1_CHECK_KEYS_OF_SECTORS = 2012,

    EM410X_SCAN               = 3000,
    EM410X_WRITE_TO_T55XX     = 3001,

    MF1_WRITE_EMU_BLOCK_DATA  = 4000,
    HF14A_SET_ANTI_COLL_DATA  = 4001,
    MF1_SET_DETECTION_ENABLE  = 4004,
    MF1_GET_DETECTION_COUNT   = 4005,
    MF1_GET_DETECTION_LOG     = 4006,
    MF1_GET_DETECTION_ENABLE  = 4007,
    MF1_READ_EMU_BLOCK_DATA   = 4008,
    MF1_GET_EMULATOR_CONFIG   = 4009,
    MF1_GET_GEN1A_MODE        = 4010,
    MF1_SET_GEN1A_MODE        = 4011,
    MF1_GET_GEN2_MODE         = 4012,
    MF1_SET_GEN2_MODE         = 4013,
    MF1_GET_BLOCK_ANTI_COLL_MODE = 4014,
    MF1_SET_BLOCK_ANTI_COLL_MODE = 4015,
    MF1_GET_WRITE_MODE        = 4016,
    MF1_SET_WRITE_MODE        = 4017,
    HF14A_GET_ANTI_COLL_DATA  = 4018,
    MF0_NTAG_GET_UID_MAGIC_MODE  = 4019,
    MF0_NTAG_SET_UID_MAGIC_MODE  = 4020,
    MF0_NTAG_READ_EMU_PAGE_DATA  = 4021,
    MF0_NTAG_WRITE_EMU_PAGE_DATA = 4022,
    MF0_NTAG_GET_VERSION_DATA    = 4023,
    MF0_NTAG_SET_VERSION_DATA    = 4024,
    MF0_NTAG_GET_SIGNATURE_DATA  = 4025,
    MF0_NTAG_SET_SIGNATURE_DATA  = 4026,
    MF0_NTAG_GET_COUNTER_DATA    = 4027,
    MF0_NTAG_SET_COUNTER_DATA    = 4028,
    MF0_NTAG_RESET_AUTH_CNT      = 4029,
    MF0_NTAG_GET_PAGE_COUNT      = 4030,

    EM410X_SET_EMU_ID         = 5000,
    EM410X_GET_EMU_ID         = 5001,
};

// Device modes (hw mode)
enum HwMode : uint8_t {
    MODE_EMULATOR = 0x00,
    MODE_READER   = 0x01,
};

// Slot sense types
enum SenseType : uint8_t {
    SENSE_UNDEFINED = 0x00,
    SENSE_LF        = 0x01,
    SENSE_HF        = 0x02,
};

// Parsed response frame
struct Response {
    bool ok = false;          // status == success codes handled by caller
    uint16_t status = 0xFFFF; // raw status word
    uint16_t command = 0xFFFF;
    std::vector<uint8_t> data;
};

// LRC used by the CU protocol: two's complement of the byte sum
uint8_t lrc(const uint8_t *data, size_t length);

// Build a request frame ready to be written on the TX characteristic
std::vector<uint8_t> buildFrame(uint16_t command, const uint8_t *data = nullptr, size_t length = 0);

// Parse a notification received on the RX characteristic
Response parseFrame(const uint8_t *raw, size_t length);

// Convenience: hex string helpers ("AABBCC" <-> bytes)
String bytesToHexSpaced(const uint8_t *data, size_t length);
std::vector<uint8_t> hexToBytes(const String &hex);

} // namespace ChameleonCli

#endif
