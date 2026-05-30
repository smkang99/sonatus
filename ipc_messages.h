/* Sonatus coding test - Protocol Definitions */
#ifndef IPC_MESSAGES_H
#define IPC_MESSAGES_H

#include <cstdint>
#include <string>

using namespace std;

// IPC Queue Names
#define SERVER_QUEUE "/ipc_state_server_q"
#define CLIENT_QUEUE_PREFIX "/ipc_client_q_"

// Server States
#define STATE_IDLE    0x00
#define STATE_READY   0x01
#define STATE_RUNNING 0x02
#define STATE_CLOSING 0x03

// Operation Codes
#define OP_START_READY 0xA0 // IDLE -> READY
#define OP_START_RUN   0xA1 // READY -> RUNNING
#define OP_STOP_RUN    0xA2 // RUNNING -> CLOSING

// Message Types
#define MSG_REQUEST  0x01
#define MSG_RESPONSE 0x10
#define MSG_NOTIFY   0x11

// Return Codes
#define RET_SUCCESS 0x00
#define RET_FAILURE 0x01

// Packet Structures (Enforce strict packing layout)
#pragma pack(push, 1)

struct Server_RequestMsg {
    uint8_t msg_type;  // 0x01
    uint8_t op_code;   // 0xA0, 0xA1, 0xA2
    uint8_t client_id; // Unique Client ID
    uint8_t reserved;  // Padding / Extra flags
};

struct Server_ResponseMsg {
    uint8_t msg_type;  // 0x10
    uint8_t ret_code;  // 0x00, 0x01
    uint8_t client_id; // Targeted Client ID
    uint8_t reserved;
};

struct Server_NotifyMsg {
    uint8_t msg_type;  // 0x11
    uint8_t prev_state;
    uint8_t curr_state;
    uint8_t reserved;
};

// Max variant size helper for buffer allocation
union IPCMessage {
    Server_RequestMsg req;
    Server_ResponseMsg resp;
    Server_NotifyMsg notify;
};

#pragma pack(pop)

#endif // IPC_MESSAGES_H
