**Generate server application and client application**
g++ -std=c++17 client.cpp -o client -lrt
g++ -std=c++17 server.cpp -o server -lrt

**Test Scenario a:** for success response
Terminal 1 (Start Server): 
executing command : ./server

Terminal 2 (Execute Client 1 in Success Mode):
executing command: ./client 1 Success

Logs are saved to execution_success_logs.txt

**Scenario B: Generating Failure (0x01) Responses**
Terminal 1 (Server Log Window Output):
executing command: ./server

Terminal 2 (Run Client 2 in Failure Simulation Mode): 
executing command: ./client 2 fail

Logs are saved to execution_fail_logs.txt

**Scenario C: 5-Second Timeout Expiry & Automated Reset**

This tracks the requirement: If there is no additional request within 5 seconds, transition to CLOSING after timeout occurs.

Terminal 2 (Advance system to READY state, then halt input):

Logs:

agios@agios-Precision-5540:~/sonatus_coding_test$ ./client 3 listen
[CLIENT] Online. ID: 3 | Running in Mode: listen
[CLIENT] Registering with server and monitoring notifications. Ctrl+C to terminate.
[CLIENT][RESP RECVD] Return Code: FAILURE (0x01)
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][BROADCAST] Server moved from State 0 to State 1
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][BROADCAST] Server moved from State 1 to State 3
[CLIENT][BROADCAST] Server moved from State 3 to State 0
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).
[CLIENT][INFO] No response packet on queue (Timed Out).


Terminal 1 (Server Log Window Output after 5 seconds of inactivity):
Logs:
agios@agios-Precision-5540:~/sonatus_coding_test$ ./server
==========================================
   STATE MACHINE IPC SERVER STARTING      
==========================================

[SERVER][REQ] Processing request from Client 3 | OpCode: 0x0 | Current Server State: 0x0
[SERVER][WARN] Invalid Operation requested for current state!
[SERVER][RESP] Sent Code (1) to Client ID: 3

[SERVER][REQ] Processing request from Client 4 | OpCode: 0xa0 | Current Server State: 0x0
[SERVER][RESP] Sent Code (0) to Client ID: 4
[SERVER][NOTIFY] State Changed: 0 -> 1

[SERVER][TIMEOUT] 5 Seconds passed with no requests in READY state.
[SERVER][NOTIFY] State Changed: 1 -> 3
[SERVER][STATE] Execution in CLOSING state. Performing maintenance/cleanup...
[SERVER][NOTIFY] State Changed: 3 -> 0



Terminal 3: Client 4 (The Trigger)

Once both the server and your monitor client are running, 
use a third terminal to send an initial, 
standalone request to kick the server from IDLE to READY. 
After this command runs, do not type anything else for 5 seconds to let the timeout trigger.

Logs:
agios@agios-Precision-5540:~/sonatus_coding_test$ ./client 4 timeout_trigger
[CLIENT] Online. ID: 4 | Running in Mode: timeout_trigger

--- Triggering IDLE -> READY and stopping to force a timeout ---
[CLIENT] Dispatched OpCode: 0xa0
[CLIENT][RESP RECVD] Return Code: SUCCESS (0x00)
[CLIENT][BROADCAST] Server moved from State 0 to State 1
[CLIENT] Holding... Check Terminal 1 and Terminal 2 for the timeout!
