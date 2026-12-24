"""A fake car for the installer's tests: an SSH server on 127.0.0.1 that runs every command in a docker container.
SPDX-License-Identifier: GPL-3.0-only"""
import socket
import subprocess
import threading

import paramiko


class FakeCar:
    def __init__(self, container):
        self.container = container
        self.damage = None        # a path ending: one byte of that file arrives wrong
        self.cut = None           # a path ending: the connection drops when that file is sent
        self.key = paramiko.RSAKey.generate(2048)
        self.sock = socket.socket()
        self.sock.bind(('127.0.0.1', 0))
        self.sock.listen(5)
        self.port = self.sock.getsockname()[1]
        threading.Thread(target=self.accept, daemon=True).start()

    def accept(self):
        while True:
            conn, _ = self.sock.accept()
            t = paramiko.Transport(conn)
            t.add_server_key(self.key)
            t.start_server(server=Server(self, t))

    def execute(self, channel, transport, command):
        data = bytearray()
        while True:
            part = channel.recv(65536)
            if not part:
                break
            data += part
        target = command.split("cat > '", 1)[1].rstrip("'") if "cat > '" in command else ''
        if self.cut and target.endswith(self.cut):
            transport.close()
            return
        if self.damage and target.endswith(self.damage):
            data[len(data) // 2] ^= 1
        r = subprocess.run(['docker', 'exec', '-i', self.container, 'sh', '-c', command], input=bytes(data),
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        channel.sendall(r.stdout)
        channel.sendall_stderr(r.stderr)
        channel.send_exit_status(r.returncode)
        channel.close()


class Server(paramiko.ServerInterface):
    def __init__(self, car, transport):
        self.car, self.transport = car, transport

    def get_allowed_auths(self, username):
        return 'password'

    def check_auth_password(self, username, password):
        return paramiko.AUTH_SUCCESSFUL if (username, password) == ('root', 'test') else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED

    def check_channel_exec_request(self, channel, command):
        threading.Thread(target=self.car.execute, args=(channel, self.transport, command.decode()), daemon=True).start()
        return True