#!/usr/bin/env python3
import subprocess
import threading
import time
import os

SERVER_EXEC = "./bin/server.out"
CLIENT_EXEC = "./bin/client.out"

SERVER_ARGS = ["/tmp/sina"]
CLIENT_ARGS = ["/tmp/sina"]

LOG_DIR = "logs"

NUM_CLIENTS = 100
REQUEST = "ls /\n"
EXIT = "exit\n"

def stream_output(pipe, logfile):
    """
    Read process output line-by-line
    and write it to logfile.
    """
    for line in iter(pipe.readline, ''):
        logfile.write(line)
        logfile.flush()
    pipe.close()


def wait_for_server_ready(proc, logfile):
    """
    Wait until server prints readiness message.
    """
    while True:
        line = proc.stdout.readline()
        if not line:
            raise RuntimeError("Server terminated before becoming ready.")

        logfile.write(line)
        logfile.flush()

        if "Server is running..." in line:
            return

def wait_for_client_ready(proc, logfile):
    """
    Wait until client prints readiness message.
    """
    while True:
        line = proc.stdout.readline()
        if not line:
            raise RuntimeError("Client terminated before becoming ready.")

        logfile.write(line)
        logfile.flush()

        if "Client is running..." in line:
            return


def run_client(client_id):
    """
    Start one client, send request,
    log output into client_<id>.log
    """
    logfile_name = f"{LOG_DIR}/client_{client_id}.log"
    with open(logfile_name, "w") as logfile:

        args = [CLIENT_EXEC] + CLIENT_ARGS

        proc = subprocess.Popen(
            args,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            bufsize=1
        )

        # Start logging thread
        log_thread = threading.Thread(
            target=stream_output,
            args=(proc.stdout, logfile),
            daemon=True
        )
        log_thread.start()

        # Send request
        proc.stdin.write(REQUEST)
        time.sleep(0.5)

        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()

        log_thread.join()

def main():
    os.makedirs(LOG_DIR, exist_ok=True)
    # Clean previous logs
    if os.path.exists(f"{LOG_DIR}/server.log"):
        os.remove(f"{LOG_DIR}/server.log")

    with open(f"{LOG_DIR}/server.log", "w") as server_log:

        server_proc = subprocess.Popen(
            [SERVER_EXEC] + SERVER_ARGS,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            bufsize=1
        )

        try:
            # Wait until server is ready
            wait_for_server_ready(server_proc, server_log)

            # Continue streaming server output in background
            server_thread = threading.Thread(
                target=stream_output,
                args=(server_proc.stdout, server_log),
                daemon=True
            )
            server_thread.start()

            # Launch clients
            threads = []
            for i in range(NUM_CLIENTS):
                t = threading.Thread(target=run_client, args=(i,))
                t.start()
                threads.append(t)

            for t in threads:
                t.join()

        finally:
            # Terminate server
            server_proc.stdin.write(EXIT)
            try:
                server_proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server_proc.kill()
                server_proc.wait()

            server_thread.join()

if __name__ == "__main__":
    main()