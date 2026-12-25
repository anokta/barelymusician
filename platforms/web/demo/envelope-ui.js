import {INSTRUMENT_CONTROLS, InstrumentControlType} from '../src/control.js';

const MAX_SECONDS = INSTRUMENT_CONTROLS[InstrumentControlType.ATTACK].maxValue;

// Layout in percentages of the curve size.
const LEFT = 3;
const TOP = 10;
const BOTTOM = 94;
const HOLD_WIDTH = 12;
const SEGMENTS = {
  attack: {minWidth: 0, width: 25},
  decay: {minWidth: 7, width: 20},
  release: {minWidth: 4, width: 26},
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
   * @param {!Array<number>} typeIndices Attack, decay, sustain and release controls.
   */
  constructor(container, controls, [attack, decay, sustain, release]) {
    /** @private @const {!Element} */
    this._container = container;

    /** @private @const {!ControlsUi} */
    this._controls = controls;

    /** @private @const {!Object<string, number>} */
    this._typeIndices = {attack, decay, sustain, release};

    this._container.className = 'envelope-curve';
    this._container.innerHTML = `
      <svg viewBox="0 0 100 100" preserveAspectRatio="none"><path></path></svg>
      <div class="envelope-point attack" title="Attack"></div>
      <div class="envelope-point decay" title="Decay and Sustain"></div>
      <div class="envelope-point release" title="Release"></div>
    `;

    this._initPoint('.attack', x => this._setSeconds('attack', x - LEFT));
    this._initPoint('.decay', (x, y) => {
      this._setSeconds('decay', x - LEFT - this._getWidth('attack'));
      const level = Math.min(Math.max((BOTTOM - y) / (BOTTOM - TOP), 0), 1);
      this._controls.set(sustain, Number(level.toFixed(2)));
    });
    this._initPoint('.release', x => {
      this._setSeconds(
          'release', x - LEFT - this._getWidth('attack') - this._getWidth('decay') - HOLD_WIDTH);
    });

    this.update();
  }

  /** Updates the curve from the control values. */
  update() {
    const sustain = this._controls.get(this._typeIndices.sustain);
    // The attack goes straight to the sustain level without a decay.
    const peak = (this._controls.get(this._typeIndices.decay) > 0) ? 1 : sustain;

    const attackX = LEFT + this._getWidth('attack');
    const decayX = attackX + this._getWidth('decay');
    const holdX = decayX + HOLD_WIDTH;
    const releaseX = holdX + this._getWidth('release');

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
   * @param {string} name
   * @return {number} Segment width, which gives more space to the shorter times.
   * @private
   */
  _getWidth(name) {
    const {minWidth, width} = SEGMENTS[name];
    return minWidth + width * Math.cbrt(this._controls.get(this._typeIndices[name]) / MAX_SECONDS);
  }

  /**
   * @param {string} name
   * @param {number} segmentWidth
   * @private
   */
  _setSeconds(name, segmentWidth) {
    const {minWidth, width} = SEGMENTS[name];
    const x = Math.min(Math.max((segmentWidth - minWidth) / width, 0), 1);
    this._controls.set(this._typeIndices[name], Number((MAX_SECONDS * x ** 3).toFixed(2)));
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
