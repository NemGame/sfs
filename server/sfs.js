const net = require('net');
const readline = require('readline');
class SFS {
    static RECONNECT_INTERVAL = 2000;
    constructor(host, port, { logReconnect = console.log, logConnect = console.log, logDisconnect = console.log, error = console.error } = {}) {
        this.logReconnect = logReconnect;
        this.logConnect = logConnect;
        this.logDisconnect = logDisconnect;
        this.error = error;
        this.host = host;
        this.port = port;
        this.connection = null;
        this.rl = null;
        this.queue = [];
        this.activeRequest = null;
    }
    connect() {
        if (this.connection) {
            this.connection.destroy();
            this.connection = null;
            if (this.rl) {
                this.rl.close();
                this.rl = null;
            }
        }
        this.connection = net.createConnection({ host: this.host, port: this.port });

        this.rl = readline.createInterface({input: this.connection});
        this.rl.on("error", () => {});

        const failPending = (err) => {
            const pending = this.queue;
            this.queue = [];
            if (this.activeRequest) {
                pending.unshift(this.activeRequest);
                this.activeRequest = null;
            }
            pending.forEach(p => p.reject(err));
        };

        this.rl.on("line", (line) => {
            if (!this.activeRequest) return;
            const pending = this.activeRequest;
            this.activeRequest = null;
            pending.resolve(line);
            this.sendNext();
        });

        this.connection.on("connect", () => {
            this.logConnect("Connection established");
        });

        this.connection.on('error', (err) => {
            this.error("SFS", "Connection error:", err.message);
            failPending(err);
            this.reconnect();
        });

        this.connection.on('close', () => {
            this.logDisconnect("Connection closed...");
            this.logReconnect("Reconnecting...");
            failPending(new Error("SFS connection closed"));
            this.reconnect();
        });
    }
    reconnect() {
        if (this.reconnecting) return;
        this.reconnecting = true;
        setTimeout(() => {
            this.reconnecting = false;
            this.connect();
        }, SFS.RECONNECT_INTERVAL);
    }
    async send(command) {
        return new Promise((resolve, reject) => {
            if (!this.connection || this.connection.destroyed || !this.connection.writable) {
                reject(new Error("No connection"));
                return;
            }
            this.queue.push({ command, resolve, reject });
            this.sendNext();
        });
    }
    sendNext() {
        if (this.activeRequest || this.queue.length === 0) return;
        if (!this.connection || this.connection.destroyed || !this.connection.writable) {
            const err = new Error("No connection");
            const pending = this.queue;
            this.queue = [];
            pending.forEach(p => p.reject(err));
            return;
        }
        this.activeRequest = this.queue.shift();
        this.connection.write(this.activeRequest.command);
    }
}

module.exports = { SFS };
