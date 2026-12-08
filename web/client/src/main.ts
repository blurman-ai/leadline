import 'maplibre-gl/dist/maplibre-gl.css';

import { setWorkerUrl } from 'maplibre-gl';
import workerUrl from 'maplibre-gl/dist/maplibre-gl-worker.mjs?worker&url';
import './styles.css';

import { WorkspaceApp } from './app';

setWorkerUrl(workerUrl);

const host = document.getElementById('app');
if (!host) throw new Error('missing #app host');

const app = new WorkspaceApp(host);
void app.start();

window.addEventListener('beforeunload', () => {
  void app.close();
});
