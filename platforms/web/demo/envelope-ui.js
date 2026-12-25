import {INSTRUMENT_CONTROLS, InstrumentControlType} from '../src/control.js';

const {ATTACK, DECAY, SUSTAIN, RELEASE} = InstrumentControlType;
const MAX_SECONDS = INSTRUMENT_CONTROLS[ATTACK].maxValue;

// Layout in percentages of the curve size.
const LEFT = 3;
const TOP = 10;
const BOTTOM = 94;
const HOLD_WIDTH = 12;
const SEGMENTS = {
  [ATTACK]: {minWidth: 0, width: 25},
  [DECAY]: {minWidth: 7, width: 20},
  [RELEASE]: {minWidth: 4, width: 26},
};
const SEGMENT_POINT_COUNT = 24;

// Segment shapes of the engine envelope, from 0 to 1.
const getAttackShape = x => 1.3 * (1 - (0.3 / 1.3) ** x);
const getDecayShape = x => 1 - 0.001 ** x;

/**
 * Implements UI of an envelope curve with draggable points.
 */
export class EnvelopeUi {
  /**
   * @param {!Element} container
   * @param {!ControlsUi} controls
   */
  constructor(container, controls) {
    /** @private @const {!Element} */
    this._container = container;

    /** @private @const {!ControlsUi} */
    this._controls = controls;

    this._container.className = 'envelope-curve';
    this._container.innerHTML = `
      <svg viewBox="0 0 100 100" preserveAspectRatio="none"><path></path></svg>
      <div class="envelope-point attack" title="Attack"></div>
      <div class="envelope-point decay" title="Decay and Sustain"></div>
      <div class="envelope-point release" title="Release"></div>
    `;

    this._initPoint('.attack', x => this._setSeconds(ATTACK, x - LEFT));
    this._initPoint('.decay', (x, y) => {
      this._setSeconds(DECAY, x - LEFT - this._getWidth(ATTACK));
      const sustain = Math.min(Math.max((BOTTOM - y) / (BOTTOM - TOP), 0), 1);
      this._controls.set(SUSTAIN, Number(sustain.toFixed(2)));
    });
    this._initPoint('.release', x => {
      this._setSeconds(
          RELEASE, x - LEFT - this._getWidth(ATTACK) - this._getWidth(DECAY) - HOLD_WIDTH);
    });

    this.update();
  }

  /** Updates the curve from the control values. */
  update() {
    const sustain = this._controls.get(SUSTAIN);
    // The attack goes straight to the sustain level without a decay.
    const peak = (this._controls.get(DECAY) > 0) ? 1 : sustain;

    const attackX = LEFT + this._getWidth(ATTACK);
    const decayX = attackX + this._getWidth(DECAY);
    const holdX = decayX + HOLD_WIDTH;
    const releaseX = holdX + this._getWidth(RELEASE);

    const points = [];
    const addSegment = (beginX, endX, begin, end, getShape) => {
      for (let i = 0; i <= SEGMENT_POINT_COUNT; ++i) {
        const x = i / SEGMENT_POINT_COUNT;
        points.push(`${beginX + (endX - beginX) * x} ${
            this._levelToY(begin + (end - begin) * getShape(x))}`);
      }
    };
    addSegment(LEFT, attackX, 0, peak, getAttackShape);
    addSegment(attackX, decayX, peak, sustain, getDecayShape);
    addSegment(holdX, releaseX, sustain, 0, getDecayShape);
    this._container.querySelector('path').setAttribute('d', `M${points.join('L')}`);

    this._movePoint('.attack', attackX, peak);
    this._movePoint('.decay', decayX, sustain);
    this._movePoint('.release', releaseX, 0);
  }

  /**
   * @param {string} selector
   * @param {function(number, number):void} onDrag
   * @private
   */
  _initPoint(selector, onDrag) {
    const point = this._container.querySelector(selector);
    point.addEventListener('pointerdown', e => point.setPointerCapture(e.pointerId));
    point.addEventListener('pointermove', e => {
      if (!point.hasPointerCapture(e.pointerId)) return;
      const rect = this._container.getBoundingClientRect();
      onDrag(
          100 * (e.clientX - rect.left) / rect.width, 100 * (e.clientY - rect.top) / rect.height);
    });
  }

  /**
   * @param {string} selector
   * @param {number} x
   * @param {number} level
   * @private
   */
  _movePoint(selector, x, level) {
    const point = this._container.querySelector(selector);
    point.style.left = `${x}%`;
    point.style.top = `${this._levelToY(level)}%`;
  }

  /**
   * @param {number} typeIndex
   * @return {number} Segment width, which gives more space to the shorter times.
   * @private
   */
  _getWidth(typeIndex) {
    const {minWidth, width} = SEGMENTS[typeIndex];
    return minWidth + width * Math.cbrt(this._controls.get(typeIndex) / MAX_SECONDS);
  }

  /**
   * @param {number} typeIndex
   * @param {number} segmentWidth
   * @private
   */
  _setSeconds(typeIndex, segmentWidth) {
    const {minWidth, width} = SEGMENTS[typeIndex];
    const x = Math.min(Math.max((segmentWidth - minWidth) / width, 0), 1);
    this._controls.set(typeIndex, Number((MAX_SECONDS * x ** 3).toFixed(2)));
  }

  /**
   * @param {number} level
   * @return {number}
   * @private
   */
  _levelToY(level) {
    return BOTTOM - (BOTTOM - TOP) * level;
  }
}
