#!/usr/bin/env node
import { defaultConfig } from '../src/config.js';
import { startGateway } from '../src/server.js';

const config = defaultConfig();
const server = await startGateway(config);
console.log(`leadline compute gateway: http://${config.host}:${config.port}/ (workers: ${config.workerCount})`);
for (const signal of ['SIGINT', 'SIGTERM']) {
  process.once(signal, async () => {
    await server.close();
    process.exit(0);
  });
}
