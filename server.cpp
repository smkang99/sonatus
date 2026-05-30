#include <iostream>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <unistd.h>
#include <cstring>
#include <chrono>
#include <set>
#include <vector>

#include "ipc_messages.h"

// Global tracking variables
uint8_t current_state = STATE_IDLE;
set<uint8_t> active_clients; // Track connected clients dynamically to broadcast notifications
mqd_t server_mq;

// Forward Declarations
void transition_to(uint8_t next_state);
void send_response(uint8_t client_id, uint8_t ret_code);

// Broadcast notifications to all known client queues
void broadcast_notify(uint8_t prev, uint8_t curr) {
    cout << "[SERVER][NOTIFY] State Changed: " << (int)prev << " -> " << (int)curr << endl;
    Server_NotifyMsg msg = { MSG_NOTIFY, prev, curr, 0x00 };
    
    // Iterate through all clients that have interacted with the server
    for (uint8_t client_id : active_clients) {
        string q_name = CLIENT_QUEUE_PREFIX + to_string(client_id);
        mqd_t c_mq = mq_open(q_name.c_str(), O_WRONLY);
        if (c_mq != (mqd_t)-1) {
            mq_send(c_mq, reinterpret_cast<const char*>(&msg), sizeof(msg), 0);
            mq_close(c_mq);
        }
    }
}

// Coordinate state engine logic
void transition_to(uint8_t next_state) {
    uint8_t prev = current_state;
    current_state = next_state;
    broadcast_notify(prev, current_state);

    // Automation Requirement: If transitioning to CLOSING, immediately clean up and step down to IDLE
    if (current_state == STATE_CLOSING) {
        cout << "[SERVER][STATE] Execution in CLOSING state. Performing maintenance/cleanup..." << endl;
        usleep(500000); // Simulate a brief hardware/software teardown block (0.5s)
        transition_to(STATE_IDLE);
    }
}

// Direct atomic transmission of responses
void send_response(uint8_t client_id, uint8_t ret_code) {
    string q_name = CLIENT_QUEUE_PREFIX + to_string(client_id);
    mqd_t c_mq = mq_open(q_name.c_str(), O_WRONLY);
    if (c_mq == (mqd_t)-1) {
        cerr << "[SERVER][ERROR] Failed to open client queue for response: " << q_name << endl;
        return;
    }
    
    Server_ResponseMsg resp = { MSG_RESPONSE, ret_code, client_id, 0x00 };
    mq_send(c_mq, reinterpret_cast<const char*>(&resp), sizeof(resp), 0);
    mq_close(c_mq);
    cout << "[SERVER][RESP] Sent Code (" << (int)ret_code << ") to Client ID: " << (int)client_id << endl;
}

int main() {
    cout << "==========================================" << endl;
    cout << "   STATE MACHINE IPC SERVER STARTING      " << endl;
    cout << "==========================================" << endl;

    // Unlink old queues if stuck open from crash states
    mq_unlink(SERVER_QUEUE);

    // Setup queue attributes
    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = sizeof(IPCMessage);
    attr.mq_curmsgs = 0;

    // Open Server Queue with Read/Write access, created if absent
    server_mq = mq_open(SERVER_QUEUE, O_RDONLY | O_CREAT, 0666, &attr);
    if (server_mq == (mqd_t)-1) {
        perror("[SERVER][CRITICAL] Failed to create master server IPC queue");
        return 1;
    }

    auto last_ready_time = chrono::steady_clock::now();

    // Main polling execution loops
    while (true) {
        char buffer[sizeof(IPCMessage)];
        struct timespec ts;
        
        // Non-blocking emulation using a short poll threshold (100ms) to allow checking for the 5s Timeout requirement
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 100000000; // 100 milliseconds
        if (ts.tv_nsec >= 1000000000) {
            ts.tv_sec += 1;
            ts.tv_nsec -= 1000000000;
        }

        ssize_t bytes_read = mq_timedreceive(server_mq, buffer, sizeof(buffer), nullptr, &ts);

        // Branching Point 1: Handle incoming message data vs handling idle timeouts
        if (bytes_read >= 0) {
            Server_RequestMsg* req = reinterpret_cast<Server_RequestMsg*>(buffer);
            
            if (req->msg_type == MSG_REQUEST) {
                active_clients.insert(req->client_id); // Remember client registry for tracking broadcast groups
                cout << "\n[SERVER][REQ] Processing request from Client " << (int)req->client_id 
                          << " | OpCode: 0x" << hex << (int)req->op_code 
                          << " | Current Server State: 0x" << (int)current_state << dec << endl;

                // Branching Point 2: Core Matrix processing the transition requests (Fulfilling failure simulation requirements)
                bool valid_transition = false;

                if (current_state == STATE_IDLE && req->op_code == OP_START_READY) {
                    valid_transition = true;
                    send_response(req->client_id, RET_SUCCESS);
                    transition_to(STATE_READY);
                    last_ready_time = chrono::steady_clock::now(); // Start / Reset timeout tracking
                } 
                else if (current_state == STATE_READY && req->op_code == OP_START_RUN) {
                    valid_transition = true;
                    send_response(req->client_id, RET_SUCCESS);
                    transition_to(STATE_RUNNING);
                } 
                else if (current_state == STATE_RUNNING && req->op_code == OP_STOP_RUN) {
                    valid_transition = true;
                    send_response(req->client_id, RET_SUCCESS);
                    transition_to(STATE_CLOSING);
                } 
                else {
                    // Invalid sequence or bad state code match => Respond failure without state moving
                    cout << "[SERVER][WARN] Invalid Operation requested for current state!" << endl;
                    send_response(req->client_id, RET_FAILURE);
                }
            }
        } else {
            // Check for READY timeout condition (5 seconds threshold)
            if (current_state == STATE_READY) {
                auto now = chrono::steady_clock::now();
                auto elapsed = chrono::duration_cast<chrono::seconds>(now - last_ready_time).count();
                
                if (elapsed >= 5) {
                    cout << "\n[SERVER][TIMEOUT] 5 Seconds passed with no requests in READY state." << endl;
                    transition_to(STATE_CLOSING);
                }
            }
        }
    }

    mq_close(server_mq);
    mq_unlink(SERVER_QUEUE);
    return 0;
}
