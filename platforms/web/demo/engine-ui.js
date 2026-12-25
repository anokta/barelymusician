import {ENGINE_CONTROLS, EngineControlType, InstrumentControlType} from '../src/control.js';
import {Engine} from '../src/engine.js';

import {ControlsUi} from './control-ui.js';
import {addDragHandle} from './drag-ui.js';
import {InstrumentUi} from './instrument-ui.js';
import {PerformerUi} from './performer-ui.js';

const MAX_PERFORMER_COUNT = 10;

/** Instrument colors, which also determine the maximum number of instruments. */
const INSTRUMENT_COLORS = Object.freeze([
  '#4dabf7',
  '#ff922b',
  '#51cf66',
  '#f06595',
  '#ffd43b',
  '#b197fc',
  '#22d3c5',
  '#ff6b6b',
  '#c0eb75',
  '#e599f7',
]);

/** Computer keyboard keys to play the selected instrument, mapped to semitones. */
const KEYBOARD_NOTES = Object.freeze({
  KeyA: 0,
  KeyW: 1,
  KeyS: 2,
  KeyE: 3,
  KeyD: 4,
  KeyF: 5,
  KeyT: 6,
  KeyG: 7,
  KeyY: 8,
  KeyH: 9,
  KeyU: 10,
  KeyJ: 11,
  KeyK: 12,
});

const CONTROL_GROUPS = [
  {
    name: 'compressor',
    namePrefix: 'Comp ',
    typeIndices: [
      EngineControlType.COMP_MIX,
      EngineControlType.COMP_ATTACK,
      EngineControlType.COMP_RELEASE,
      EngineControlType.COMP_THRESHOLD,
      EngineControlType.COMP_RATIO,
    ],
  },
  {
    name: 'sidechain',
    namePrefix: 'Sidechain ',
    typeIndices: [
      EngineControlType.SIDECHAIN_MIX,
      EngineControlType.SIDECHAIN_ATTACK,
      EngineControlType.SIDECHAIN_RELEASE,
      EngineControlType.SIDECHAIN_THRESHOLD,
      EngineControlType.SIDECHAIN_RATIO,
    ],
  },
  {
    name: 'delay',
    namePrefix: 'Delay ',
    typeIndices: [
      EngineControlType.DELAY_MIX,
      EngineControlType.DELAY_TIME,
      EngineControlType.DELAY_FEEDBACK,
      EngineControlType.DELAY_LPF_CUTOFF,
      EngineControlType.DELAY_HPF_CUTOFF,
      EngineControlType.DELAY_PING_PONG,
      EngineControlType.DELAY_REVERB_SEND,
    ],
  },
  {
    name: 'reverb',
    namePrefix: 'Reverb ',
    typeIndices: [
      EngineControlType.REVERB_MIX,
      EngineControlType.REVERB_DAMPING,
      EngineControlType.REVERB_ROOM_SIZE,
      EngineControlType.REVERB_STEREO_WIDTH,
      EngineControlType.REVERB_FREEZE,
    ],
  },
];

const PERCENT_CONTROLS = [
  EngineControlType.GAIN,
  EngineControlType.COMP_MIX,
  EngineControlType.SIDECHAIN_MIX,
  EngineControlType.DELAY_MIX,
  EngineControlType.DELAY_FEEDBACK,
  EngineControlType.DELAY_PING_PONG,
  EngineControlType.DELAY_REVERB_SEND,
  EngineControlType.REVERB_MIX,
  EngineControlType.REVERB_DAMPING,
  EngineControlType.REVERB_ROOM_SIZE,
  EngineControlType.REVERB_STEREO_WIDTH,
];

const TEMPO_CONTROL = Object.freeze({
  name: 'Tempo',
  valueType: 'int',
  defaultValue: 120,
  minValue: 30,
  maxValue: 720,
});

const DEFAULT_INSTRUMENT_CONTROLS = Object.freeze({
  [InstrumentControlType.GAIN]: 0.9,
  [InstrumentControlType.ATTACK]: 0.01,
});

const DEFAULT_STATE = Object.freeze({
  tempo: 120,
  controls: {
    [EngineControlType.GAIN]: 0.8,
    [EngineControlType.DELAY_TIME]: 0.5,
    [EngineControlType.DELAY_FEEDBACK]: 0.2,
    [EngineControlType.DELAY_PING_PONG]: 0.5,
    [EngineControlType.REVERB_DAMPING]: 0.25,
    [EngineControlType.REVERB_ROOM_SIZE]: 0.6,
  },
  instruments: [{handle: 1, controls: DEFAULT_INSTRUMENT_CONTROLS}],
  performers: [{
    instrumentHandle: 1,
    loopLength: 8,
    notes: [
      {position: 0, duration: 0.5, pitch: 2, gain: 1},
      {position: 0.5, duration: 0.5, pitch: 5, gain: 1},
      {position: 1, duration: 1, pitch: 9, gain: 1},
      {position: 2.5, duration: 0.5, pitch: 12, gain: 1},
      {position: 3, duration: 0.5, pitch: 9, gain: 1},
      {position: 3.5, duration: 1.5, pitch: 10, gain: 1},
      {position: 4, duration: 1.5, pitch: 2, gain: 0.5},
      {position: 5, duration: 0.5, pitch: 9, gain: 1},
      {position: 5.5, duration: 0.5, pitch: 5, gain: 1},
      {position: 6, duration: 1, pitch: 7, gain: 1},
      {position: 6, duration: 1.5, pitch: 0, gain: 0.5},
      {position: 7, duration: 0.5, pitch: 4, gain: 1},
    ],
  }],
});

/**
 * Returns the entries from the bottom to the top of the page, which is the order to create them in.
 * @param {!Map<number, (!InstrumentUi|!PerformerUi)>} uis
 * @return {!Array<!Array>}
 */
function getOrderedEntries(uis) {
  return Array.from(uis).sort(([, a], [, b]) => b.container.offsetTop - a.container.offsetTop);
}

export class EngineUi {
  /**
   * @param {!Object} options
   */
  constructor({container, audioContext, state}) {
    /** @private @const {!Element} */
    this._container = container;

    // Start from a random color on each load.
    const colorOffset = Math.floor(Math.random() * INSTRUMENT_COLORS.length);

    /** @private @const {!Array<string>} */
    this._instrumentColors =
        [...INSTRUMENT_COLORS.slice(colorOffset), ...INSTRUMENT_COLORS.slice(0, colorOffset)];

    /** @private {number} */
    this._tempo = 0.0;

    /** @private @const {!Map<number, !InstrumentUi>} */
    this._instruments = new Map();

    /** @private @const {!Map<number, !PerformerUi>} */
    this._performers = new Map();

    /** @private {?InstrumentUi} */
    this._selectedInstrument = null;

    /** @private @const {!Engine} */
    this._engine = new Engine(audioContext, () => this._init(state));

    this._container.innerHTML = `
      <div class="engine-actions">
        <button class="save" title="Save"><i class="material-icons">save</i></button>
        <button class="reset" title="Reset"><i class="material-icons">restart_alt</i></button>
        <button class="info" title="About"><i class="material-icons">help_outline</i></button>
      </div>
      <dialog class="info-dialog">
        <form method="dialog">
          <button title="Close"><i class="material-icons">close</i></button>
          <p>A real-time music engine with sample accurate timing.</p>
          <p>Also available for C++, Godot, Unity, VST, and Daisy.</p>
          <p>
            <a href="https://github.com/anokta/barelymusician" target="_blank"
                rel="noopener noreferrer">github.com/anokta/barelymusician</a>
          </p>
          <p class="credit">
            by <a href="https://bsky.app/profile/anokta.io" target="_blank"
                rel="noopener noreferrer">anokta</a>
          </p>
        </form>
      </dialog>

      <div class="engine-transport">
        <button class="play-pause" title="Play"><i class="material-icons">play_arrow</i></button>
        <button class="stop" title="Stop"><i class="material-icons">stop</i></button>
        <div class="transport-controls"></div>
      </div>

      <div class="engine-status"></div>
      <div class="hint keyboard-hint">
        A to K: play the selected instrument | Z/X: octave down/up | space: play/pause |
        backspace: stop
      </div>

      <details class="panel engine-panel">
        <summary class="name">global</summary>
        <div class="controls"></div>
      </details>
      <div class="engine-components">
        <div>
          <button class="create create-instrument">Create Instrument</button>
          <div class="instruments"></div>
        </div>
        <div>
          <button class="create create-performer">Create Performer</button>
          <div class="performers"></div>
        </div>
      </div>
    `;

    const transportControls = this._container.querySelector('.transport-controls');

    /** @private @const {!ControlsUi} */
    this._tempoControls =
        new ControlsUi('tempo', [TEMPO_CONTROL], (_, tempo) => this._setTempo(tempo));
    this._tempoControls.addControls(transportControls, [0]);

    /** @private @const {!ControlsUi} */
    this._controls = new ControlsUi(
        'engine', ENGINE_CONTROLS, (typeIndex, value) => this._engine.setControl(typeIndex, value),
        PERCENT_CONTROLS);
    this._controls.addControls(transportControls, [EngineControlType.GAIN]);
    for (const group of CONTROL_GROUPS) {
      this._controls.addGroup(this._container.querySelector('.engine-panel .controls'), group);
    }

    /** @private @const {!Element} */
    this._status = this._container.querySelector('.engine-status');

    /** @private {?Performer} */
    this._metronome = null;
  }

  /**
   * @param {string} stateStr
   * @private
   */
  _init(stateStr) {
    this._metronome = this._engine.createPerformer();
    this._attachEvents();

    try {
      this._loadState(stateStr ? JSON.parse(decodeURIComponent(atob(stateStr))) : DEFAULT_STATE);
    } catch (error) {
      console.error('Failed to load state:', error);
      this._loadState(DEFAULT_STATE);
    }

    const update = () => {
      this._engine.update();
      for (const performerUi of this._performers.values()) {
        performerUi.update();
      }
      this._updateStatus();
      requestAnimationFrame(update);
    };
    update();
  }

  /**
   * Loads a state, replacing all instruments and performers.
   * @param {!Object} state
   * @private
   */
  _loadState({tempo, controls, instruments, performers}) {
    this._clear();

    this._tempoControls.set(0, tempo);
    this._controls.setAll(controls);

    /** @type {!Map<number, !InstrumentUi>} */
    const instrumentUis = new Map();
    for (const {handle, controls, octave} of instruments) {
      instrumentUis.set(handle, this._createInstrument(controls, octave));
    }
    for (const {instrumentHandle, loopLength, notes, octave} of performers) {
      this._createPerformer(loopLength, notes, octave)
          .setInstrument(instrumentUis.get(instrumentHandle) ?? null);
    }
  }

  /**
   * Saves the current state into a string.
   * @return {string}
   * @private
   */
  _saveState() {
    return btoa(encodeURIComponent(JSON.stringify({
      tempo: this._tempo,
      controls: this._controls.values,
      instruments: getOrderedEntries(this._instruments)
                       .map(([handle, instrumentUi]) => ({handle, ...instrumentUi.state})),
      performers: getOrderedEntries(this._performers).map(([_, performerUi]) => performerUi.state),
    })));
  }

  /** @private */
  _attachEvents() {
    this._container.querySelector('.create-instrument')
        .addEventListener('click', () => this._createInstrument());
    this._container.querySelector('.create-performer').addEventListener('click', () => {
      this._createPerformer(4, [], this._selectedInstrument?.octave)
          .setInstrument(this._selectedInstrument);
    });
    this._container.querySelector('.reset').addEventListener('click', () => {
      history.replaceState(null, '', location.pathname);
      location.reload();  // start over with a new engine
    });
    this._container.querySelector('.save').addEventListener('click', () => {
      this._setPlaying(false);
      const url = `${location.origin}${location.pathname}#${this._saveState()}`;
      history.replaceState(null, '', url);
      navigator.clipboard.writeText(url).then(
          () => alert('Link copied to clipboard!'), () => alert('Link saved to the address bar.'));
    });

    const infoDialog = this._container.querySelector('.info-dialog');
    this._container.querySelector('.info').addEventListener('click', () => {
      infoDialog.showModal();
      document.activeElement.blur();  // do not highlight the first button
    });
    infoDialog.addEventListener('click', e => {
      if (e.target === infoDialog) infoDialog.close();  // clicked outside
    });

    // Transport.
    this._container.querySelector('.play-pause')
        .addEventListener('click', () => this._setPlaying(!this._metronome.isPlaying));
    this._container.querySelector('.stop').addEventListener('click', () => this._stop());
    document.addEventListener('visibilitychange', () => {
      if (document.hidden) this._setPlaying(false);
    });

    // Computer keyboard.
    const pressedKeys = new Map();
    const isTyping = e => e.target.matches('input[type="number"], select');
    document.addEventListener('keydown', e => {
      if (e.altKey || e.ctrlKey || e.metaKey || isTyping(e)) return;
      if (e.code === 'Space') {
        e.preventDefault();  // do not scroll the page or click the focused button
        if (!e.repeat) this._setPlaying(!this._metronome.isPlaying);
        return;
      }
      if (e.code === 'Backspace') {
        this._stop();
        return;
      }
      if (e.repeat || pressedKeys.has(e.code) || !this._selectedInstrument) return;
      if (e.code === 'KeyZ' || e.code === 'KeyX') {
        this._selectedInstrument.octave += (e.code === 'KeyX') ? 1 : -1;
        return;
      }
      if (KEYBOARD_NOTES[e.code] === undefined) return;
      const semitone = this._selectedInstrument.octave * 12 + KEYBOARD_NOTES[e.code];
      pressedKeys.set(e.code, {instrumentUi: this._selectedInstrument, semitone});
      this._selectedInstrument.setNoteOn(semitone);
    });
    const releaseKey = code => {
      const pressedKey = pressedKeys.get(code);
      if (!pressedKey) return;
      pressedKey.instrumentUi.setNoteOff(pressedKey.semitone);
      pressedKeys.delete(code);
    };
    document.addEventListener('keyup', e => {
      if (e.code === 'Space' && !isTyping(e)) e.preventDefault();
      releaseKey(e.code);
    });
    this._container.addEventListener('change', e => {
      if (e.target.matches('select')) e.target.blur();  // return the keyboard to playing
    });
    window.addEventListener('blur', () => {
      for (const code of pressedKeys.keys()) {
        releaseKey(code);
      }
      for (const instrumentUi of this._instruments.values()) {
        instrumentUi.releasePiano();
      }
      this._engine.update();  // the next frame may be too late if the page gets hidden
    });
  }

  /** @private */
  _clear() {
    this._stop();
    for (const performerUi of this._performers.values()) {
      performerUi.destroy();
    }
    this._performers.clear();
    for (const instrumentUi of this._instruments.values()) {
      instrumentUi.destroy();
    }
    this._instruments.clear();
    this._selectInstrument(null);
  }

  /**
   * @param {!Object<number, number>=} controls
   * @param {number=} octave
   * @return {!InstrumentUi}
   * @private
   */
  _createInstrument(controls = DEFAULT_INSTRUMENT_CONTROLS, octave = 0) {
    const container = document.createElement('div');
    container.className = 'panel instrument';
    this._container.querySelector('.instruments').prepend(container);

    const usedColors = Array.from(this._instruments.values(), instrumentUi => instrumentUi.color);
    const instrument = this._engine.createInstrument();
    const instrumentUi = new InstrumentUi({
      container,
      instrument,
      color: this._instrumentColors.find(color => !usedColors.includes(color)),
      controls,
      octave,
      onDestroy: () => {
        instrumentUi.destroy();
        this._instruments.delete(instrument.handle);
        this._updateAllPerformerInstrumentSelects();
        if (this._selectedInstrument === instrumentUi) {
          this._selectInstrument(Array.from(this._instruments.values()).pop() ?? null);
        }
      },
    });
    addDragHandle(container);
    container.addEventListener('pointerdown', () => this._selectInstrument(instrumentUi));

    this._instruments.set(instrument.handle, instrumentUi);
    this._updateAllPerformerInstrumentSelects();
    this._selectInstrument(instrumentUi);
    return instrumentUi;
  }

  /**
   * @param {number=} loopLength
   * @param {!Array<!Object>=} notes
   * @param {number=} octave
   * @return {!PerformerUi}
   * @private
   */
  _createPerformer(loopLength = 4, notes = [], octave = 0) {
    const container = document.createElement('div');
    container.className = 'panel performer';
    this._container.querySelector('.performers').prepend(container);

    const performerUi = new PerformerUi({
      container,
      engine: this._engine,
      metronome: this._metronome,
      instruments: this._instruments,
      loopLength,
      notes,
      octave,
      onDestroy: () => {
        performerUi.destroy();
        this._performers.delete(performerUi.performer.handle);
      },
    });
    addDragHandle(container);
    if (this._metronome.isPlaying) {
      performerUi.performer.start();
    }

    this._performers.set(performerUi.performer.handle, performerUi);
    return performerUi;
  }

  /**
   * @param {?InstrumentUi} instrumentUi
   * @private
   */
  _selectInstrument(instrumentUi) {
    this._selectedInstrument?.container.classList.remove('selected');
    this._selectedInstrument = instrumentUi;
    this._selectedInstrument?.container.classList.add('selected');
  }

  /**
   * @param {boolean} isPlaying
   * @private
   */
  _setPlaying(isPlaying) {
    for (const performer of this._allPerformers()) {
      isPlaying ? performer.start() : performer.stop();
    }
    const playPauseButton = this._container.querySelector('.play-pause');
    playPauseButton.title = isPlaying ? 'Pause' : 'Play';
    playPauseButton.querySelector('i').textContent = isPlaying ? 'pause' : 'play_arrow';
    this._engine.update();  // the next frame may be too late if the page freezes or gets hidden
  }

  /** @private */
  _stop() {
    this._setPlaying(false);
    for (const performer of this._allPerformers()) {
      performer.setPosition(0.0);
    }
  }

  /**
   * @param {number} tempo
   * @private
   */
  _setTempo(tempo) {
    this._tempo = tempo;
    this._engine.setSpeed(tempo / 60.0);
  }

  /**
   * @return {!Iterable<!Performer>}
   * @private
   */
  * _allPerformers() {
    yield this._metronome;
    for (const performerUi of this._performers.values()) {
      yield performerUi.performer;
    }
  }

  /** @private */
  _updateAllPerformerInstrumentSelects() {
    for (const performerUi of this._performers.values()) {
      performerUi.updateInstrumentSelect();
    }
  }

  /** @private */
  _updateStatus() {
    const instrumentCount = this._instruments.size;
    const performerCount = this._performers.size;
    this._status.textContent = `Instruments: ${instrumentCount} | Performers: ${
        performerCount} | Position: ${this._metronome.position.toFixed(1)}`;
    // Cycle through the pastel colors every 8 beats.
    this._container.querySelector('.credit a').style.color =
        `hsl(${30 + 45 * this._metronome.position} 50% 78%)`;
    this._container.querySelector('.create-instrument').disabled =
        (instrumentCount >= INSTRUMENT_COLORS.length);
    this._container.querySelector('.create-performer').disabled =
        (performerCount >= MAX_PERFORMER_COUNT);
  }
}
