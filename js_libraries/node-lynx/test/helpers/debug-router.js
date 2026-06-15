const assert = require('assert');
const net = require('net');
const { spawn } = require('child_process');

const REQUEST_TIMEOUT_MS = 30000;
const SESSION_TIMEOUT_MS = 30000;

function delay(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function encodeMessage(message) {
  const body = Buffer.from(JSON.stringify(message));
  const frame = Buffer.alloc(20 + body.length);
  frame.writeUInt32BE(1, 0);
  frame.writeUInt32BE(101, 4);
  frame.writeUInt32BE(0, 8);
  frame.writeUInt32BE(body.length + 4, 12);
  frame.writeUInt32BE(body.length, 16);
  body.copy(frame, 20);
  return frame;
}

function decodeFrames(buffer) {
  const messages = [];
  let offset = 0;
  while (buffer.length - offset >= 20) {
    const length = buffer.readUInt32BE(offset + 16);
    if (buffer.length - offset < 20 + length) {
      break;
    }
    const body = buffer.subarray(offset + 20, offset + 20 + length);
    messages.push(JSON.parse(body.toString('utf8')));
    offset += 20 + length;
  }
  return {
    messages,
    remaining: buffer.subarray(offset),
  };
}

function sendMessage(port, message, predicate, timeoutMs = REQUEST_TIMEOUT_MS) {
  return new Promise((resolve, reject) => {
    const socket = net.createConnection({ host: '127.0.0.1', port });
    let buffer = Buffer.alloc(0);
    let settled = false;
    const timer = setTimeout(() => {
      settled = true;
      socket.destroy();
      reject(
        new Error(
          `timed out waiting for DebugRouter response: ${JSON.stringify(
            message
          )}`
        )
      );
    }, timeoutMs);

    const finish = (callback, value) => {
      if (settled) {
        return;
      }
      settled = true;
      clearTimeout(timer);
      socket.destroy();
      callback(value);
    };

    socket.on('connect', () => {
      socket.write(encodeMessage(message));
    });
    socket.on('data', (chunk) => {
      buffer = Buffer.concat([buffer, chunk]);
      const decoded = decodeFrames(buffer);
      buffer = decoded.remaining;
      for (const response of decoded.messages) {
        if (predicate(response)) {
          finish(resolve, response);
          return;
        }
      }
    });
    socket.on('error', (error) => {
      finish(reject, error);
    });
  });
}

async function waitForCliReady(child) {
  let stdout = '';
  let stderr = '';
  let settled = false;

  return new Promise((resolve, reject) => {
    const timer = setTimeout(() => {
      settled = true;
      reject(
        new Error(
          `node-lynx CLI did not initialize DebugRouter\nstdout:\n${stdout}\nstderr:\n${stderr}`
        )
      );
    }, REQUEST_TIMEOUT_MS);

    const cleanup = () => {
      clearTimeout(timer);
      child.stdout.off('data', onStdout);
      child.stderr.off('data', onStderr);
      child.off('exit', onExit);
    };
    const onStdout = (chunk) => {
      stdout += chunk.toString();
      if (stdout.includes('Node Lynx debug-router initialized.')) {
        settled = true;
        cleanup();
        resolve({ stdout, stderr });
      }
    };
    const onStderr = (chunk) => {
      stderr += chunk.toString();
    };
    const onExit = (code, signal) => {
      if (settled) {
        return;
      }
      settled = true;
      cleanup();
      reject(
        new Error(
          `node-lynx CLI exited before DebugRouter was ready: code=${code} signal=${signal}\nstdout:\n${stdout}\nstderr:\n${stderr}`
        )
      );
    };

    child.stdout.on('data', onStdout);
    child.stderr.on('data', onStderr);
    child.once('exit', onExit);
  });
}

async function waitForChildExit(child) {
  if (child.exitCode !== null || child.signalCode !== null) {
    return { code: child.exitCode, signal: child.signalCode };
  }
  return new Promise((resolve) => {
    child.once('exit', (code, signal) => resolve({ code, signal }));
  });
}

async function initialize(port) {
  const response = await sendMessage(
    port,
    { event: 'Initialize', data: port },
    (message) => message.event === 'Register'
  );
  assert.strictEqual(response.data.info.App, 'NodeLynxCLI');
  return response;
}

async function sendAppMessage(port, clientId, method, params) {
  const id = Math.floor(Math.random() * 40000) + 10000;
  const response = await sendMessage(
    port,
    {
      event: 'Customized',
      data: {
        type: 'App',
        sender: clientId,
        data: {
          client_id: clientId,
          session_id: -1,
          message: { id, method, params: { ...params } },
        },
      },
    },
    (message) => {
      if (message.event !== 'Customized' || message.data.type !== 'App') {
        return false;
      }
      const payload = JSON.parse(message.data.data.message);
      return payload.id === id;
    }
  );
  const payload = JSON.parse(response.data.data.message);
  const result = JSON.parse(payload.result);
  assert.strictEqual(result.code, 0, `${method} failed: ${payload.result}`);
  return result;
}

async function listSessions(port, clientId) {
  const response = await sendMessage(
    port,
    {
      event: 'Customized',
      data: {
        type: 'ListSession',
        sender: clientId,
        data: {
          client_id: clientId,
        },
      },
    },
    (message) =>
      message.event === 'Customized' && message.data.type === 'SessionList'
  );
  return response.data.data;
}

async function waitForSession(port, clientId) {
  const start = Date.now();
  while (Date.now() - start < SESSION_TIMEOUT_MS) {
    const sessions = await listSessions(port, clientId);
    if (sessions.length > 0) {
      return sessions[sessions.length - 1];
    }
    await delay(250);
  }
  throw new Error('timed out waiting for node-lynx DebugRouter session');
}

async function sendCDPMessage(port, clientId, sessionId, method, params) {
  const id = Math.floor(Math.random() * 40000) + 10000;
  const response = await sendMessage(
    port,
    {
      event: 'Customized',
      data: {
        type: 'CDP',
        sender: clientId,
        data: {
          client_id: clientId,
          session_id: sessionId,
          message: { id, method, params },
        },
      },
    },
    (message) => {
      if (message.event !== 'Customized' || message.data.type !== 'CDP') {
        return false;
      }
      const payload = JSON.parse(message.data.data.message);
      return payload.id === id;
    }
  );
  const payload = JSON.parse(response.data.data.message);
  if (payload.error) {
    throw new Error(`CDP ${method} failed: ${payload.error.message}`);
  }
  return payload.result;
}

async function runDebugRouterProtocolSmoke({
  packageRoot,
  cliPath,
  templateUrl,
  port = 8901,
  clientId = port,
}) {
  const child = spawn(process.execPath, [
    cliPath,
    'render',
    '--timeout',
    String(REQUEST_TIMEOUT_MS),
  ], {
    cwd: packageRoot,
    stdio: ['ignore', 'pipe', 'pipe'],
  });

  try {
    await waitForCliReady(child);
    await initialize(port);

    await sendAppMessage(port, clientId, 'App.openPage', { url: templateUrl });

    const session = await waitForSession(port, clientId);
    assert.strictEqual(typeof session.session_id, 'number');

    await sendCDPMessage(port, clientId, session.session_id, 'DOM.enable', {
      useCompression: false,
    });
    const document = await sendCDPMessage(
      port,
      clientId,
      session.session_id,
      'DOM.getDocument',
      {
        depth: 1,
      }
    );
    assert(document.root, 'expected DOM.getDocument to return a root node');

    await sendAppMessage(port, clientId, 'App.closePage');
    const { code, signal } = await waitForChildExit(child);
    assert.strictEqual(signal, null);
    assert.strictEqual(code, 0);
  } finally {
    if (child.exitCode === null && child.signalCode === null) {
      child.kill('SIGTERM');
      await waitForChildExit(child);
    }
  }
}

module.exports = {
  runDebugRouterProtocolSmoke,
};
