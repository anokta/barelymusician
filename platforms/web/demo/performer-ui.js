import {addRepeatingClickListener} from './control-ui.js';
import {getNoteName, MAX_OCTAVE, MIN_OCTAVE, Note} from './note.js';

const PITCH_COUNT = 13;
const ROW_COUNT = PITCH_COUNT + 1;   // including the position markers
const ROW_HEIGHT = 100 / ROW_COUNT;  // %
const GRID_DIVISIONS = 16;
const COLUMN_COUNT = GRID_DIVISIONS + 1.5;  // including the note names and the right margin
const GRID_SIZE = 100 / COLUMN_COUNT;       // %
const MAX_LOOP_LENGTH = 16;

// Randomized notes stay in D minor pentatonic, so that they fit together with other performers.
const RANDOM_PITCHES = [0, 2, 5, 7, 9, 12];
const RANDOM_PITCH_STEPS = [-2, -1, -1, 1, 1, 2];
const RANDOM_DURATIONS = [1, 1, 2, 2, 3];
const RANDOM_REST_CHANCE = 0.2;
const RANDOM_MIN_DURATION = 0.25;  // beats

const DOUBLE_CLICK_MS = 300;
const EDGE_THRESHOLD = 6;  // px

/**
 * @param {!Array<number>} values
 * @return {number}
 */
function pickRandom(values) {
  return values[Math.floor(Math.random() * values.length)];
}

/**
 * Implements UI of a musical performer that loops a clip of notes.
 */
export class PerformerUi {
  /**
   * @param {!Object} options
   */
  constructor({container, engine, metronome, instruments, loopLength, notes, octave, onDestroy}) {
    /** @private @const {!Element} */
    this._container = container;

    /** @private @const {!Engine} */
    this._engine = engine;

    /** @private @const {!Performer} */
    this._metronome = metronome;

    /** @private @const {!Map<number, !InstrumentUi>} */
    this._instruments = instruments;

    /** @public @const {!Performer} */
    this.performer = engine.createPerformer();
    this.performer.setLooping(true);

    /** @private {?InstrumentUi} */
    this._instrumentUi = null;

    /** @private {!Array<!Note>} */
    this._notes = [];

    /** @private {number} */
    this._loopLength = 0.0;

    /** @private {number} */
    this._octave = 0;

    /** @private {?Note} */
    this._lastClickedNote = null;

    /** @private {number} */
    this._lastClickTime = 0.0;

    // The first performer of the engine is the metronome.
    this._container.innerHTML = `
      <label class="name">performer#${this.performer.handle - 1}</label>
      <div class="performer-controls">
        <span class="stepper">
          <button class="loop-dec" title="Shorten Loop">-</button>
          <span class="loop-length"></span>
          <button class="loop-inc" title="Lengthen Loop">+</button>
        </span>
        <span class="stepper">
          <button class="octave-down" title="Octave Down">-</button>
          <span class="octave"></span>
          <button class="octave-up" title="Octave Up">+</button>
        </span>
        <span class="performer-actions">
          <select class="instrument-select"></select>
          <button class="clear" title="Clear"><i class="material-icons">cleaning_services</i></button>
          <button class="randomize" title="Randomize"><i class="material-icons">casino</i></button>
        </span>
      </div>
      <div class="clip"></div>
      <div class="hint">click or drag to add, drag to move or resize, double-click to delete</div>
      <button class="delete" title="Delete Performer">
        <i class="material-icons">delete</i>
      </button>
    `;

    /** @private @const {!Element} */
    this._clip = this._container.querySelector('.clip');
    this._clip.addEventListener('pointerdown', e => this._onPointerDown(e));

    /** @private @const {!Element} */
    this._playhead = document.createElement('div');
    this._playhead.className = 'clip-playhead';

    /** @private @const {!Element} */
    this._instrumentSelect = this._container.querySelector('.instrument-select');
    this._instrumentSelect.addEventListener(
        'change',
        () => this.setInstrument(this._instruments.get(Number(this._instrumentSelect.value))));
    this.updateInstrumentSelect();

    addRepeatingClickListener(
        this._container.querySelector('.loop-dec'), () => this.loopLength = this._loopLength - 1);
    addRepeatingClickListener(
        this._container.querySelector('.loop-inc'), () => this.loopLength = this._loopLength + 1);
    this._container.querySelector('.octave-down')
        .addEventListener('click', () => this.octave = this._octave - 1);
    this._container.querySelector('.octave-up')
        .addEventListener('click', () => this.octave = this._octave + 1);
    this._container.querySelector('.clear').addEventListener('click', () => {
      this._destroyAllNotes();
      this._renderClip();
    });
    this._container.querySelector('.randomize').addEventListener('click', () => this._randomize());
    this._container.querySelector('.delete').addEventListener('click', onDestroy);

    for (const note of notes) {
      this._addNote(note);
    }
    this.loopLength = loopLength;
    this.octave = octave;
  }

  /** Destroys the performer and removes its UI. */
  destroy() {
    this._destroyAllNotes();
    this.performer.destroy();
    this._container.remove();
  }

  /** @return {!Element} */
  get container() {
    return this._container;
  }

  /**
   * Sets the instrument to play the notes.
   * @param {?InstrumentUi} instrumentUi
   */
  setInstrument(instrumentUi) {
    if (this._instrumentUi === instrumentUi) return;
    this._instrumentUi?.instrument.setAllNotesOff();
    this._instrumentUi = instrumentUi;
    this._instrumentSelect.value = instrumentUi?.instrument.handle ?? 0;
    this._container.style.setProperty('--color', instrumentUi?.color ?? '');
    for (const note of this._notes) {
      note.setInstrument(instrumentUi?.instrument);
    }
  }

  /** Updates the instrument select options. */
  updateInstrumentSelect() {
    this._instrumentSelect.replaceChildren(new Option('none', 0));
    for (const [handle, {color}] of this._instruments) {
      const option = new Option(`instrument#${handle}`, handle);
      option.style.color = color;
      this._instrumentSelect.add(option);
    }
    this.setInstrument(this._instruments.get(this._instrumentUi?.instrument.handle) ?? null);
    this._instrumentSelect.value = this._instrumentUi?.instrument.handle ?? 0;
  }

  /** Updates the playhead and the active notes. */
  update() {
    this._playhead.style.left = `${this._positionToX(this.performer.position)}%`;
    for (const note of this._notes) {
      note.div?.classList.toggle('active', note.isActive);
    }
  }

  /** @param {number} newLoopLength */
  set loopLength(newLoopLength) {
    newLoopLength = Math.min(Math.max(newLoopLength, 1), MAX_LOOP_LENGTH);
    if (this._loopLength === newLoopLength) return;
    this._loopLength = newLoopLength;
    this.performer.setLoopLength(newLoopLength);
    this.performer.syncTo(this._metronome);
    this._container.querySelector('.loop-length').textContent =
        `${newLoopLength} beat${newLoopLength > 1 ? 's' : ''}`;
    this._renderClip();
  }

  /** @param {number} newOctave */
  set octave(newOctave) {
    this._octave = Math.min(Math.max(newOctave, MIN_OCTAVE), MAX_OCTAVE);
    this._container.querySelector('.octave').textContent = getNoteName(this._octave * 12);
    this._renderClip();
  }

  /**
   * @return {{
   *   instrumentHandle: number,
   *   loopLength: number,
   *   octave: number,
   *   notes: !Array<!Object>
   * }}
   */
  get state() {
    return {
      instrumentHandle: this._instrumentUi?.instrument.handle ?? 0,
      loopLength: this._loopLength,
      octave: this._octave,
      notes: this._notes.map(note => note.state),
    };
  }

  /**
   * @param {{position: number, duration: number, pitch: number, gain: number}} params
   * @return {!Note}
   * @private
   */
  _addNote(params) {
    const note = new Note(this._engine, this.performer, params);
    note.setInstrument(this._instrumentUi?.instrument);
    this._notes.push(note);
    return note;
  }

  /**
   * @param {!Note} note
   * @private
   */
  _removeNote(note) {
    note.destroy();
    note.div.remove();
    this._notes.splice(this._notes.indexOf(note), 1);
  }

  /** @private */
  _destroyAllNotes() {
    for (const note of this._notes) {
      note.destroy();
    }
    this._notes = [];
  }

  /**
   * Replaces the notes with a random phrase that repeats with a different ending.
   * @private
   */
  _randomize() {
    this._destroyAllNotes();

    const step = this._loopLength / GRID_DIVISIONS;
    const minCellCount = Math.ceil(RANDOM_MIN_DURATION / step);
    const halfCellCount = GRID_DIVISIONS / 2;

    const phrase = [];
    for (let cell = 0; cell < halfCellCount;) {
      const cellCount = Math.min(pickRandom(RANDOM_DURATIONS) * minCellCount, halfCellCount - cell);
      if (cell === 0 || Math.random() > RANDOM_REST_CHANCE) {
        phrase.push({cell, cellCount});
      }
      cell += cellCount;
    }

    let index = Math.floor(Math.random() * RANDOM_PITCHES.length);
    for (const beginCell of [0, halfCellCount]) {
      phrase.forEach((note, i) => {
        if (beginCell === 0 || i >= phrase.length / 2) {
          const steps = RANDOM_PITCH_STEPS.filter(step => index + step in RANDOM_PITCHES);
          index += pickRandom(steps);
          note.index = index;
        }
        index = note.index;
        this._addNote({
          position: (beginCell + note.cell) * step,
          duration: note.cellCount * step,
          pitch: this._octave * 12 + RANDOM_PITCHES[index],
        });
      });
    }
    this._renderClip();
  }

  /**
   * Starts adding, moving, resizing or deleting a note.
   * @param {!PointerEvent} e
   * @private
   */
  _onPointerDown(e) {
    if (e.button !== 0) return;
    const rect = this._clip.getBoundingClientRect();
    const getColumn = clientX => Math.floor((clientX - rect.left) * COLUMN_COUNT / rect.width);
    const getRow = clientY => Math.floor((clientY - rect.top) * ROW_COUNT / rect.height);
    const getCell = clientX => Math.min(Math.max(getColumn(clientX) - 1, 0), GRID_DIVISIONS - 1);
    const getPitch = clientY =>
        this._octave * 12 + Math.min(Math.max(PITCH_COUNT - getRow(clientY), 0), PITCH_COUNT - 1);

    const step = this._loopLength / GRID_DIVISIONS;
    let note = this._notes.find(note => note.div === e.target);
    let dragMode = 'move';
    if (note) {
      if (note === this._lastClickedNote && e.timeStamp - this._lastClickTime < DOUBLE_CLICK_MS) {
        this._removeNote(note);
        this._lastClickedNote = null;
        return;
      }
      this._lastClickedNote = note;
      this._lastClickTime = e.timeStamp;
      const noteRect = note.div.getBoundingClientRect();
      const edgeThreshold = Math.min(EDGE_THRESHOLD, noteRect.width / 4);
      if (e.clientX - noteRect.left < edgeThreshold) {
        dragMode = 'resize-left';
      } else if (noteRect.right - e.clientX < edgeThreshold) {
        dragMode = 'resize-right';
      }
    } else {
      const column = getColumn(e.clientX);
      if (column < 1 || column > GRID_DIVISIONS || getRow(e.clientY) < 1) return;
      note = this._addNote(
          {position: getCell(e.clientX) * step, duration: step, pitch: getPitch(e.clientY)});
      this._renderClip();
      dragMode = 'resize-right';
    }

    const beginCell = Math.round(note.position / step);
    const endCell = Math.min(
        Math.max(Math.round((note.position + note.duration) / step), beginCell + 1),
        GRID_DIVISIONS);
    const beginPointerCell = getCell(e.clientX);
    const beginPointerPitch = getPitch(e.clientY);

    const onPointerMove = moveEvent => {
      const cell = getCell(moveEvent.clientX);
      if (cell !== beginPointerCell || getPitch(moveEvent.clientY) !== beginPointerPitch) {
        this._lastClickedNote = null;  // dragging is not clicking
      }
      if (dragMode === 'move') {
        const newBeginCell = Math.min(
            Math.max(beginCell + cell - beginPointerCell, 0),
            GRID_DIVISIONS - (endCell - beginCell));
        note.position = newBeginCell * step;
        note.pitch = getPitch(moveEvent.clientY);
      } else if (dragMode === 'resize-left') {
        const newBeginCell = Math.min(cell, endCell - 1);
        note.position = newBeginCell * step;
        note.duration = (endCell - newBeginCell) * step;
      } else {
        note.duration = (Math.max(cell + 1, beginCell + 1) - beginCell) * step;
      }
      this._layoutNote(note);
    };
    const onPointerUp = () => {
      this._clip.removeEventListener('pointermove', onPointerMove);
      this._clip.removeEventListener('pointerup', onPointerUp);
      this._clip.removeEventListener('pointercancel', onPointerUp);
    };
    this._clip.setPointerCapture(e.pointerId);
    this._clip.addEventListener('pointermove', onPointerMove);
    this._clip.addEventListener('pointerup', onPointerUp);
    this._clip.addEventListener('pointercancel', onPointerUp);
    e.preventDefault();
  }

  /** @private */
  _renderClip() {
    this._clip.replaceChildren();

    // Pitch rows.
    for (let pitch = 0; pitch < PITCH_COUNT; ++pitch) {
      const top = `${(PITCH_COUNT - pitch) * ROW_HEIGHT}%`;
      this._addClipElement('clip-row', {
        top,
        left: `${GRID_SIZE}%`,
        width: `${GRID_DIVISIONS * GRID_SIZE}%`,
        height: `${ROW_HEIGHT}%`,
      });
      this._addClipElement('clip-note-name', {top}).textContent =
          getNoteName(this._octave * 12 + pitch);
    }

    // Grid lines and position markers.
    for (let i = 0; i <= GRID_DIVISIONS; ++i) {
      const left = `${(i + 1) * GRID_SIZE}%`;
      this._addClipElement('clip-gridline', {
        top: `${ROW_HEIGHT}%`,
        left,
        height: `${100 - ROW_HEIGHT}%`,
      });
      if (i % 2 === 0) {
        this._addClipElement('clip-marker', {left}).textContent =
            Number((this._loopLength * i / GRID_DIVISIONS).toFixed(3));
      }
    }

    // Notes.
    for (const note of this._notes) {
      note.div = this._addClipElement('clip-note', {height: `calc(${ROW_HEIGHT}% - 2px)`});
      this._layoutNote(note);
    }

    this._playhead.style.top = `${ROW_HEIGHT}%`;
    this._playhead.style.height = `${100 - ROW_HEIGHT}%`;
    this._clip.appendChild(this._playhead);
  }

  /**
   * @param {string} className
   * @param {!Object<string, string>} style
   * @return {!Element}
   * @private
   */
  _addClipElement(className, style) {
    const element = document.createElement('div');
    element.className = className;
    Object.assign(element.style, style);
    this._clip.appendChild(element);
    return element;
  }

  /**
   * @param {!Note} note
   * @private
   */
  _layoutNote(note) {
    const endPosition = Math.min(note.position + note.duration, this._loopLength);
    const row = PITCH_COUNT - (note.pitch - this._octave * 12);

    // Hide the notes that are outside of the visible loop length and octave.
    note.div.hidden = (note.position >= this._loopLength || row < 1 || row > PITCH_COUNT);
    note.div.style.left = `${this._positionToX(note.position)}%`;
    note.div.style.width = `${this._positionToX(endPosition) - this._positionToX(note.position)}%`;
    note.div.style.top = `${row * ROW_HEIGHT}%`;
  }

  /**
   * @param {number} position
   * @return {number} Percentage of the clip width.
   * @private
   */
  _positionToX(position) {
    return (1 + position * GRID_DIVISIONS / this._loopLength) * GRID_SIZE;
  }
}
