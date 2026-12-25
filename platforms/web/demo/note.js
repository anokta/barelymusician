import {Command} from '../src/command.js';

export const MIN_OCTAVE = -3;
export const MAX_OCTAVE = 3;

const BASE_OCTAVE = 4;
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

/**
 * Returns the name of a given note in semitones.
 * @param {number} semitone
 * @return {string}
 */
export function getNoteName(semitone) {
  const octave = Math.floor(semitone / 12);
  return `${NOTE_NAMES[semitone - 12 * octave]}${BASE_OCTAVE + octave}`;
}

/**
 * Returns the corresponding note pitch for a given note in semitones.
 * @param {number} semitone
 * @return {number}
 */
export function semitoneToPitch(semitone) {
  return semitone / 12.0;
}

/**
 * Returns the corresponding note in semitones for a given note pitch.
 * @param {number} pitch
 * @return {number}
 */
export function pitchToSemitone(pitch) {
  return Math.round(pitch * 12.0);
}

/**
 * A note in a performer clip that is played by a task.
 */
export class Note {
  /**
   * @param {!Engine} engine
   * @param {!Performer} performer
   * @param {{position: number, duration: number, pitch: number, gain: number}} params
   */
  constructor(engine, performer, {position, duration, pitch, gain = 1.0}) {
    /** @private {number} */
    this._position = position;

    /** @private {number} */
    this._duration = duration;

    /** @private {number} */
    this._pitch = pitch;

    /** @private @const {number} */
    this._gain = gain;

    /** @private {?Instrument} */
    this._instrument = null;

    /** @private @const {!Task} */
    this._task = engine.createTask({performer, position, duration});

    /** @public {?Element} */
    this.div = null;
  }

  /** Destroys the note. */
  destroy() {
    this._task.destroy();
  }

  /**
   * Sets the instrument to play the note.
   * @param {?Instrument} instrument
   */
  setInstrument(instrument) {
    this._instrument = instrument;
    this._updateCommands();
  }

  /** @return {{position: number, duration: number, pitch: number, gain: number}} */
  get state() {
    return {
      position: this._position,
      duration: this._duration,
      pitch: this._pitch,
      gain: this._gain
    };
  }

  /** @param {number} newDuration */
  set duration(newDuration) {
    if (this._duration === newDuration) return;
    this._duration = newDuration;
    this._task.setDuration(newDuration);
  }

  /** @param {number} newPitch */
  set pitch(newPitch) {
    if (this._pitch === newPitch) return;
    const oldPitch = this._pitch;
    this._pitch = newPitch;
    this._updateCommands();
    if (this._instrument && this.isActive) {
      this._instrument.setNoteOff(semitoneToPitch(oldPitch));
      this._instrument.setNoteOn(semitoneToPitch(newPitch), this._gain);
    }
  }

  /** @param {number} newPosition */
  set position(newPosition) {
    if (this._position === newPosition) return;
    this._position = newPosition;
    this._task.setPosition(newPosition);
  }

  /** @return {number} */
  get duration() {
    return this._duration;
  }

  /** @return {boolean} */
  get isActive() {
    return this._task.isActive;
  }

  /** @return {number} */
  get pitch() {
    return this._pitch;
  }

  /** @return {number} */
  get position() {
    return this._position;
  }

  /** @private */
  _updateCommands() {
    if (!this._instrument) {
      this._task.setCommands();
      return;
    }
    const pitch = semitoneToPitch(this._pitch);
    this._task.setCommands({
      beginCommands: [Command.instrument(this._instrument.handle).setNoteOn(pitch, this._gain)],
      endCommands: [Command.instrument(this._instrument.handle).setNoteOff(pitch)],
    });
  }
}
