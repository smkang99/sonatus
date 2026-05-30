#include <iostream>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <unistd.h>
#include <string>
#include <cstring>

#include "ipc_messages.h"

using namespace std;

mqd_t client_mq;
string client_q_name;

void clean_exit() {
    mq_close(client_mq);
    mq_unlink(client_q_name.c_str());
}

// Function to safely dispatch an intentional state transition request packet
void dispatch_request(mqd_t s_mq, uint8_t client_id, uint8_t op_code) {
    Server_RequestMsg req = { MSG_REQUEST, op_code, client_id, 0x00 };
    cout << "[CLIENT] Dispatched OpCode: 0x" << hex << (int)op_code << dec << endl;
    if (mq_send(s_mq, reinterpret_cast<const char*>(&req), sizeof(req), 0) == -1) {
        perror("[CLIENT][ERROR] Call to mq_send failed");
    }
}

// Listen for incoming responses or state notifications
void read_incoming() {
    char buffer[sizeof(IPCMessage)];
    struct timespec ts;

    // Set explicit non-blocking read cutoff constraint (1.5 seconds wait max)
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;
    ts.tv_nsec += 500000000; // +0.5 seconds
    if (ts.tv_nsec >= 1000000000) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000;
    }

    ssize_t bytes = mq_timedreceive(client_mq, buffer, sizeof(buffer), nullptr, &ts);
    if (bytes >= 0) {
        uint8_t type = static_cast<uint8_t>(buffer[0]);
        if (type == MSG_RESPONSE) {
            Server_ResponseMsg* r = reinterpret_cast<Server_ResponseMsg*>(buffer);
            cout << "[CLIENT][RESP RECVD] Return Code: " 
                 << (r->ret_code == RET_SUCCESS ? "SUCCESS (0x00)" : "FAILURE (0x01)") << endl;
        } else if (type == MSG_NOTIFY) {
            Server_NotifyMsg* n = reinterpret_cast<Server_NotifyMsg*>(buffer);
            cout << "[CLIENT][BROADCAST] Server moved from State " << (int)n->prev_state 
                 << " to State " << (int)n->curr_state << endl;
        }
    } else {
        // Keeps the 1.5s heartbeat print active when no message is present
        cout << "[CLIENT][INFO] No response packet on queue (Timed Out)." << endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        cerr << "Usage Error. Format: " << argv[0] << " <Client_ID> <Mode: success | timeout_trigger | fail | listen>" << endl;
        return 1;
    }

    uint8_t client_id = stoi(argv[1]);
    string mode = argv[2];

    client_q_name = CLIENT_QUEUE_PREFIX + to_string(client_id);
    mq_unlink(client_q_name.c_str());

    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = sizeof(IPCMessage);
    attr.mq_curmsgs = 0;

    // Open custom inbound queue unique to this specific runtime client ID
    client_mq = mq_open(client_q_name.c_str(), O_RDONLY | O_CREAT, 0666, &attr);
    mqd_t s_mq = mq_open(SERVER_QUEUE, O_WRONLY);

    if (s_mq == (mqd_t)-1) {
        cerr << "[CLIENT][CRITICAL] State server is unreachable. Is it active?" << endl;
        clean_exit();
        return 1;
    }

    cout << "[CLIENT] Online. ID: " << (int)client_id << " | Running in Mode: " << mode << endl;

    // Simulation logic based on chosen mode
    if (mode == "success") {
        // Linear path through system lifecycle
        cout << "\n--- Triggering IDLE -> READY ---" << endl;
        dispatch_request(s_mq, client_id, OP_START_READY);
        read_incoming(); // Read immediate Response packet
        read_incoming(); // Read Broadcast Notify packet

        cout << "\n--- Triggering READY -> RUNNING ---" << endl;
        dispatch_request(s_mq, client_id, OP_START_RUN);
        read_incoming();
        read_incoming();

        cout << "\n--- Triggering RUNNING -> CLOSING -> IDLE ---" << endl;
        dispatch_request(s_mq, client_id, OP_STOP_RUN);
        read_incoming();
        read_incoming(); // Notice of Closing
        read_incoming(); // Notice of Idle (Auto cleanup)
    }
    else if (mode == "timeout_trigger") {
        // ONLY send the READY command, then stop completely so the server hangs
        cout << "\n--- Triggering IDLE -> READY and stopping to force a timeout ---" << endl;
        dispatch_request(s_mq, client_id, OP_START_READY);
        read_incoming(); // Read response
        read_incoming(); // Read broadcast
        cout << "[CLIENT] Holding... Check Terminal 1 and Terminal 2 for the timeout!" << endl;
    }
    else if (mode == "fail") {
        // Intentionally fire out-of-order codes to generate Failure (0x01) scenarios (Bonus 2)
        cout << "\n--- Injecting Out-Of-Sequence Opcode Error (OP_STOP_RUN dispatched while Server is IDLE) ---" << endl;
        dispatch_request(s_mq, client_id, OP_STOP_RUN);
        read_incoming(); 
    } 
    else if (mode == "listen") {
        cout << "[CLIENT] Registering with server and monitoring notifications. Ctrl+C to terminate." << endl;

        // Send a registration ping so this client is included in future broadcasts.
        Server_RequestMsg ping = { MSG_REQUEST, 0x00, client_id, 0x00 };
        mq_send(s_mq, reinterpret_cast<const char*>(&ping), sizeof(ping), 0);

        while (true) {
            read_incoming();
        }
    }

    clean_exit();
    return 0;
}
