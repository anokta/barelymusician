import {EngineUi} from './engine-ui.js';

const audioContext = new AudioContext();
await audioContext.audioWorklet.addModule('../src/processor.js');

// Audio starts suspended until the first user gesture.
for (const type of ['click', 'keydown', 'touchend']) {
  document.addEventListener(type, () => audioContext.resume());
}

new EngineUi({
  container: document.querySelector('.engine'),
  audioContext,
  state: location.hash.slice(1),
});
