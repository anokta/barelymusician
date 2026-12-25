import {INSTRUMENT_CONTROLS, InstrumentControlType, OscMode, SliceMode} from '../src/control.js';

import {ControlsUi} from './control-ui.js';
import {EnvelopeUi} from './envelope-ui.js';
import {getNoteName, MAX_OCTAVE, MIN_OCTAVE, pitchToSemitone, semitoneToPitch} from './note.js';

const CONTROLS = {
  ...INSTRUMENT_CONTROLS,
  [InstrumentControlType.SLICE_MODE]: {
    ...INSTRUMENT_CONTROLS[InstrumentControlType.SLICE_MODE],
    defaultValue: SliceMode.LOOP,
  },
};

const MAIN_CONTROLS = [
  InstrumentControlType.GAIN,
  InstrumentControlType.PITCH_SHIFT,
  InstrumentControlType.STEREO_PAN,
];

const CONTROL_GROUPS = [
  {
    name: 'envelope',
    typeIndices: [],
    envelopeTypeIndices: [
      InstrumentControlType.ATTACK,
      InstrumentControlType.DECAY,
      InstrumentControlType.SUSTAIN,
      InstrumentControlType.RELEASE,
    ],
  },
  {
    name: 'oscillator',
    namePrefix: 'Osc ',
    typeIndices: [
      InstrumentControlType.OSC_MIX,
      InstrumentControlType.OSC_MODE,
      InstrumentControlType.OSC_NOISE_MIX,
      InstrumentControlType.OSC_PITCH_SHIFT,
      InstrumentControlType.OSC_SHAPE,
      InstrumentControlType.OSC_SKEW,
      InstrumentControlType.SLICE_MODE,
    ],
  },
  {
    name: 'bit crusher',
    namePrefix: 'Crush ',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.CRUSH_DEPTH,
      InstrumentControlType.CRUSH_RATE,
    ],
  },
  {
    name: 'distortion',
    namePrefix: 'Distortion ',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.DISTORTION_MIX,
      InstrumentControlType.DISTORTION_DRIVE,
    ],
  },
  {
    name: 'filter',
    namePrefix: 'Filter ',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.FILTER_CUTOFF,
      InstrumentControlType.FILTER_RESONANCE,
      InstrumentControlType.FILTER_TONE,
      InstrumentControlType.FILTER_SWEEP,
    ],
    envelopeTypeIndices: [
      InstrumentControlType.FILTER_ATTACK,
      InstrumentControlType.FILTER_DECAY,
      InstrumentControlType.FILTER_SUSTAIN,
      InstrumentControlType.FILTER_RELEASE,
    ],
  },
  {
    name: 'chorus',
    namePrefix: 'Chorus ',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.CHORUS_MIX,
      InstrumentControlType.CHORUS_DEPTH,
      InstrumentControlType.CHORUS_RATE,
    ],
  },
  {
    name: 'send effects',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.DELAY_SEND,
      InstrumentControlType.REVERB_SEND,
      InstrumentControlType.SIDECHAIN_SEND,
    ],
  },
  {
    name: 'polyphony',
    isOpen: false,
    typeIndices: [
      InstrumentControlType.RETRIGGER,
      InstrumentControlType.VOICE_COUNT,
    ],
  },
];

// Ranges to randomize the controls in. The other controls, such as gain and the sample mix, are
// left unchanged.
const RANDOM_RANGES = [
  {typeIndex: InstrumentControlType.ATTACK, min: 0.01, max: 0.5, exponent: 3},
  {typeIndex: InstrumentControlType.DECAY, min: 0.05, max: 1.5, exponent: 2},
  {typeIndex: InstrumentControlType.SUSTAIN, min: 0.3, max: 1},
  {typeIndex: InstrumentControlType.RELEASE, min: 0.05, max: 2, exponent: 2},
  {typeIndex: InstrumentControlType.OSC_MODE, min: 0, max: OscMode.COUNT - 1, exponent: 3, step: 1},
  {typeIndex: InstrumentControlType.OSC_NOISE_MIX, min: 0, max: 0.4, exponent: 3},
  {typeIndex: InstrumentControlType.OSC_PITCH_SHIFT, min: -1, max: 1, step: 1},
  {typeIndex: InstrumentControlType.OSC_SHAPE, min: 0, max: 1},
  {typeIndex: InstrumentControlType.OSC_SKEW, min: -0.8, max: 0.8},
  {typeIndex: InstrumentControlType.SLICE_MODE, min: 0, max: SliceMode.COUNT - 1, step: 1},
  {typeIndex: InstrumentControlType.CRUSH_DEPTH, min: 0, max: 0.4, exponent: 3},
  {typeIndex: InstrumentControlType.CRUSH_RATE, min: 0, max: 0.4, exponent: 3},
  {typeIndex: InstrumentControlType.DISTORTION_MIX, min: 0, max: 0.6, exponent: 2},
  {typeIndex: InstrumentControlType.DISTORTION_DRIVE, min: 0.2, max: 0.8},
  {typeIndex: InstrumentControlType.FILTER_CUTOFF, min: 0.4, max: 0.8},
  {typeIndex: InstrumentControlType.FILTER_RESONANCE, min: 0.3, max: 0.7},
  {typeIndex: InstrumentControlType.FILTER_TONE, min: -0.5, max: 0.5},
  {typeIndex: InstrumentControlType.FILTER_SWEEP, min: 0, max: 0.6},
  {typeIndex: InstrumentControlType.FILTER_ATTACK, min: 0, max: 0.5, exponent: 3},
  {typeIndex: InstrumentControlType.FILTER_DECAY, min: 0.05, max: 1.5, exponent: 2},
  {typeIndex: InstrumentControlType.FILTER_SUSTAIN, min: 0, max: 1},
  {typeIndex: InstrumentControlType.FILTER_RELEASE, min: 0.05, max: 2, exponent: 2},
  {typeIndex: InstrumentControlType.CHORUS_MIX, min: 0, max: 0.5},
  {typeIndex: InstrumentControlType.CHORUS_DEPTH, min: 0.2, max: 0.7},
  {typeIndex: InstrumentControlType.CHORUS_RATE, min: 0.3, max: 0.6},
  {typeIndex: InstrumentControlType.DELAY_SEND, min: 0, max: 0.4, exponent: 2},
  {typeIndex: InstrumentControlType.REVERB_SEND, min: 0, max: 0.5},
];

const PERCENT_CONTROLS = [
  InstrumentControlType.GAIN,
  InstrumentControlType.OSC_MIX,
  InstrumentControlType.OSC_NOISE_MIX,
  InstrumentControlType.CRUSH_DEPTH,
  InstrumentControlType.DISTORTION_MIX,
  InstrumentControlType.DISTORTION_DRIVE,
  InstrumentControlType.FILTER_RESONANCE,
  InstrumentControlType.FILTER_SWEEP,
  InstrumentControlType.CHORUS_MIX,
  InstrumentControlType.CHORUS_DEPTH,
  InstrumentControlType.DELAY_SEND,
  InstrumentControlType.REVERB_SEND,
  InstrumentControlType.SIDECHAIN_SEND,
];

const KEY_COUNT = 13;
const BLACK_KEYS = [1, 3, 6, 8, 10];
const WHITE_KEY_WIDTH = 12.5;  // %
const BLACK_KEY_WIDTH = 7.5;   // %

/**
 * Implements UI of a musical instrument.
 */
export class InstrumentUi {
  /**
   * @param {!Object} options
   */
  constructor({container, instrument, color, controls, octave, onDestroy}) {
    /** @private @const {!Element} */
    this._container = container;

    /** @public @const {!Instrument} */
    this.instrument = instrument;

    /** @public @const {string} */
    this.color = color;
    this._container.style.setProperty('--color', color);

    this._container.innerHTML = `
      <details>
        <summary class="name">instrument#${instrument.handle}</summary>
      </details>
      <div class="main-controls"></div>
      <button class="randomize" title="Randomize"><i class="material-icons">casino</i></button>
      <div class="controls"></div>
      <div class="keyboard">
        <span class="stepper">
          <button class="octave-up" title="Octave Up">+</button>
          <span class="octave"></span>
          <button class="octave-down" title="Octave Down">-</button>
        </span>
        <div class="piano"></div>
      </div>
      <button class="delete" title="Delete Instrument">
        <i class="material-icons">delete</i>
      </button>
    `;

    /** @private @const {!Object<number, !EnvelopeUi>} */
    this._envelopes = {};

    /** @private @const {!ControlsUi} */
    this._controls =
        new ControlsUi(`instrument${instrument.handle}`, CONTROLS, (typeIndex, value) => {
          instrument.setControl(typeIndex, value);
          this._envelopes[typeIndex]?.update();
        }, PERCENT_CONTROLS);
    this._controls.addControls(this._container.querySelector('.main-controls'), MAIN_CONTROLS);
    const controlsContainer = this._container.querySelector('.controls');

    for (const group of CONTROL_GROUPS) {
      const groupContainer = this._controls.addGroup(controlsContainer, group);
      if (group.envelopeTypeIndices) {
        this._addEnvelope(groupContainer, group.envelopeTypeIndices, group.namePrefix);
      }
    }
    this._controls.set(InstrumentControlType.SLICE_MODE, SliceMode.LOOP);
    for (const typeIndex in controls) {
      this._controls.set(typeIndex, controls[typeIndex]);
    }

    /** @private @const {!Set<number>} */
    this._activeSemitones = new Set();

    this._initPiano();
    this.octave = octave;
    this._container.querySelector('.octave-down')
        .addEventListener('click', () => this.octave = this._octave - 1);
    this._container.querySelector('.octave-up')
        .addEventListener('click', () => this.octave = this._octave + 1);
    this._container.querySelector('.randomize').addEventListener('click', () => this._randomize());
    this._container.querySelector('.delete').addEventListener('click', onDestroy);

    this.instrument.setSampleData([{pitch: 0.0, url: 'data/sample.wav'}]);
  }

  /** Destroys the instrument and removes its UI. */
  destroy() {
    this.instrument.destroy();
    this._container.remove();
  }

  /**
   * Sets a note off.
   * @param {number} semitone
   */
  setNoteOff(semitone) {
    this.instrument.setNoteOff(semitoneToPitch(semitone));
  }

  /**
   * Sets a note on.
   * @param {number} semitone
   */
  setNoteOn(semitone) {
    this.instrument.setNoteOn(semitoneToPitch(semitone));
  }

  /** @return {!Element} */
  get container() {
    return this._container;
  }

  /** @return {{controls: !Object<number, number>, octave: number}} */
  get state() {
    return {controls: this._controls.values, octave: this._octave};
  }

  /** @param {number} newOctave */
  set octave(newOctave) {
    this._octave = Math.min(Math.max(newOctave, MIN_OCTAVE), MAX_OCTAVE);
    this._container.querySelector('.octave').textContent = getNoteName(this._octave * 12);
    this._updateKeys();
  }

  /** @return {number} */
  get octave() {
    return this._octave;
  }

  /**
   * Adds an envelope curve with its control inputs to a container.
   * @param {!Element} container
   * @param {!Array<number>} typeIndices
   * @param {string=} namePrefix
   * @private
   */
  _addEnvelope(container, typeIndices, namePrefix) {
    const envelope = document.createElement('div');
    envelope.className = 'envelope';
    container.appendChild(envelope);
    const curve = document.createElement('div');
    envelope.appendChild(curve);
    this._controls.addControls(envelope, typeIndices, namePrefix);

    const envelopeUi = new EnvelopeUi(curve, this._controls, typeIndices);
    for (const typeIndex of typeIndices) {
      this._envelopes[typeIndex] = envelopeUi;
    }
  }

  /** @private */
  _randomize() {
    for (const {typeIndex, min, max, exponent = 1, step = 0.01} of RANDOM_RANGES) {
      // Higher exponents favor the values closer to the minimum.
      const value = min + (max - min) * Math.random() ** exponent;
      this._controls.set(typeIndex, Number((Math.round(value / step) * step).toFixed(2)));
    }
  }

  /** @private */
  _updateKeys() {
    for (const key of this._container.querySelectorAll('.key')) {
      key.classList.toggle(
          'active', this._activeSemitones.has(this._octave * 12 + Number(key.dataset.semitone)));
    }
  }

  /** @private */
  _initPiano() {
    const piano = this._container.querySelector('.piano');
    let whiteKeyCount = 0;
    for (let semitone = 0; semitone < KEY_COUNT; ++semitone) {
      const key = document.createElement('div');
      key.dataset.semitone = semitone;
      if (BLACK_KEYS.includes(semitone % 12)) {
        key.className = 'black key';
        key.style.left = `${whiteKeyCount * WHITE_KEY_WIDTH - BLACK_KEY_WIDTH / 2}%`;
        key.style.width = `${BLACK_KEY_WIDTH}%`;
      } else {
        key.className = 'white key';
        key.style.left = `${whiteKeyCount++ * WHITE_KEY_WIDTH}%`;
        key.style.width = `${WHITE_KEY_WIDTH}%`;
      }
      piano.appendChild(key);
    }

    // Each pointer plays one note at a time, sliding across the keys while pressed.
    const pressedNotes = new Map();
    const press = (pointerId, semitone) => {
      const pressedNote = pressedNotes.get(pointerId);
      if (pressedNote === semitone) return;
      if (pressedNote !== undefined) this.setNoteOff(pressedNote);
      if (semitone === undefined) {
        pressedNotes.delete(pointerId);
      } else {
        pressedNotes.set(pointerId, semitone);
        this.setNoteOn(semitone);
      }
    };

    /** @public @const {function():void} Releases the piano keys that are being held. */
    this.releasePiano = () => {
      for (const pointerId of pressedNotes.keys()) {
        press(pointerId, undefined);
      }
    };

    piano.addEventListener('pointerdown', e => {
      if (!e.target.dataset.semitone) return;
      e.target.releasePointerCapture(e.pointerId);
      press(e.pointerId, this._octave * 12 + Number(e.target.dataset.semitone));
    });
    piano.addEventListener('pointerover', e => {
      if (pressedNotes.has(e.pointerId) && e.target.dataset.semitone) {
        press(e.pointerId, this._octave * 12 + Number(e.target.dataset.semitone));
      }
    });
    for (const type of ['pointerup', 'pointercancel', 'pointerleave']) {
      piano.addEventListener(type, e => press(e.pointerId, undefined));
    }

    this.instrument.onNoteBegin = pitch => {
      this._activeSemitones.add(pitchToSemitone(pitch));
      this._updateKeys();
    };
    this.instrument.onNoteEnd = pitch => {
      this._activeSemitones.delete(pitchToSemitone(pitch));
      this._updateKeys();
    };
  }
}
