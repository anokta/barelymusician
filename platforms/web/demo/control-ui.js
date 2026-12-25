/**
 * Returns whether the page is shown on a small screen, where the panels start collapsed.
 * @return {boolean}
 */
export function isSmallScreen() {
  return matchMedia('(max-width: 640px)').matches;
}

const HOLD_DELAY_MS = 400;
const HOLD_INTERVAL_MS = 100;

/**
 * Adds a click listener to a button that keeps repeating while the button is held.
 * @param {!Element} button
 * @param {function():void} onClick
 */
export function addRepeatingClickListener(button, onClick) {
  let timeout = null;
  let hasRepeated = false;

  const repeat = () => {
    hasRepeated = true;
    onClick();
    timeout = setTimeout(repeat, HOLD_INTERVAL_MS);
  };

  button.addEventListener('pointerdown', e => {
    if (e.button !== 0) return;
    clearTimeout(timeout);
    hasRepeated = false;
    timeout = setTimeout(repeat, HOLD_DELAY_MS);
  });
  for (const type of ['pointerup', 'pointerleave', 'pointercancel']) {
    button.addEventListener(type, () => clearTimeout(timeout));
  }
  button.addEventListener('click', () => {
    // Skip the click that ends a hold.
    if (!hasRepeated) onClick();
    hasRepeated = false;
  });
}

/**
 * Implements UI of a set of controls.
 */
export class ControlsUi {
  /**
   * @param {string} idPrefix
   * @param {!Object} controls
   * @param {function(number, number):void} setControl
   * @param {!Array<number>=} percentTypeIndices Controls to show as percentages.
   */
  constructor(idPrefix, controls, setControl, percentTypeIndices = []) {
    /** @private @const {string} */
    this._idPrefix = idPrefix;

    /** @private @const {!Object} */
    this._controls = controls;

    /** @private @const {function(number, number):void} */
    this._setControl = setControl;

    /** @private @const {!Array<number>} */
    this._percentTypeIndices = percentTypeIndices;

    /** @private @const {!Object<number, function(number):void>} */
    this._inputSetters = {};

    /** @private @const {!Object<number, number>} */
    this._values = {};
  }

  /**
   * Adds control inputs to a container.
   * @param {!Element} container
   * @param {!Array<number>} typeIndices
   * @param {string=} namePrefix Prefix to omit from the control names.
   */
  addControls(container, typeIndices, namePrefix = '') {
    for (const typeIndex of typeIndices) {
      const control = this._controls[typeIndex];
      this._inputSetters[typeIndex] = this._createControl(
          container, `${this._idPrefix}-control-${typeIndex}`, control.name.replace(namePrefix, ''),
          control, this._percentTypeIndices.includes(typeIndex),
          value => this.set(typeIndex, value));
      this._values[typeIndex] = Number(control.defaultValue);
      this._inputSetters[typeIndex](this._values[typeIndex]);
    }
  }

  /**
   * Adds a collapsible group of control inputs to a container.
   * @param {!Element} container
   * @param {{name: string, typeIndices: !Array<number>, namePrefix: string=, isOpen: boolean=}}
   *     group
   * @return {!Element} Element of the group.
   */
  addGroup(container, {name, typeIndices, namePrefix, isOpen = true}) {
    const details = document.createElement('details');
    details.className = 'control-group';
    details.open = isOpen;
    details.innerHTML = `<summary>${name}</summary>`;
    container.appendChild(details);
    this.addControls(details, typeIndices, namePrefix);
    return details;
  }

  /**
   * Returns a control value.
   * @param {number} typeIndex
   * @return {number}
   */
  get(typeIndex) {
    return this._values[typeIndex];
  }

  /**
   * Sets a control value.
   * @param {number} typeIndex
   * @param {number} value
   */
  set(typeIndex, value) {
    this._values[typeIndex] = value;
    this._inputSetters[typeIndex](value);
    this._setControl(Number(typeIndex), value);
  }

  /**
   * Sets all control values, using the defaults for the missing ones.
   * @param {!Object<number, number>} values
   */
  setAll(values) {
    for (const typeIndex in this._controls) {
      this.set(typeIndex, values[typeIndex] ?? Number(this._controls[typeIndex].defaultValue));
    }
  }

  /**
   * Returns the control values that differ from their defaults.
   * @return {!Object<number, number>}
   */
  get values() {
    return Object.fromEntries(
        Object.entries(this._values)
            .filter(
                ([typeIndex, value]) => value !== Number(this._controls[typeIndex].defaultValue)));
  }

  /**
   * Creates the input of a control.
   * @param {!Element} parentContainer
   * @param {string} id
   * @param {string} name
   * @param {!Object} control
   * @param {boolean} isPercent
   * @param {function(number):void} onChange
   * @return {function(number):void} Function that updates the input value.
   * @private
   */
  _createControl(parentContainer, id, name, control, isPercent, onChange) {
    const container = document.createElement('div');
    container.className = 'control';
    parentContainer.appendChild(container);

    const label = document.createElement('label');
    label.textContent = name;
    label.htmlFor = id;
    container.appendChild(label);

    if (typeof control.valueType === 'object') {  // enum type
      const select = document.createElement('select');
      select.id = id;
      for (const [key, value] of Object.entries(control.valueType)) {
        if (key === 'COUNT') continue;
        select.add(new Option(key.length > 2 ? key[0] + key.slice(1).toLowerCase() : key, value));
      }
      select.addEventListener('change', () => onChange(Number(select.value)));
      container.appendChild(select);
      return value => select.value = value;
    }

    if (control.valueType === 'bool') {
      const checkbox = document.createElement('input');
      checkbox.type = 'checkbox';
      checkbox.id = id;
      checkbox.addEventListener('change', () => onChange(checkbox.checked ? 1.0 : 0.0));
      container.appendChild(checkbox);
      return value => checkbox.checked = (value > 0.0);
    }

    const slider = document.createElement('input');
    slider.type = 'range';
    slider.id = id;
    const number = document.createElement('input');
    number.type = 'number';
    number.className = 'value-input';
    for (const input of [slider, number]) {
      input.min = control.minValue;
      input.max = control.maxValue;
      input.step = (control.valueType === 'int') ? 1 : 0.01;
      container.appendChild(input);
    }

    // Percentages only change how the number is shown.
    const scale = isPercent ? 100 : 1;
    const toNumber = value => isPercent ? Math.round(value * scale) : value;
    if (isPercent) {
      number.min = control.minValue * scale;
      number.max = control.maxValue * scale;
      number.step = 1;
      const percent = document.createElement('span');
      percent.className = 'percent';
      percent.appendChild(number);
      container.appendChild(percent);
    }

    slider.addEventListener('input', () => onChange(Number(slider.value)));
    number.addEventListener('change', () => {
      let value = Number(number.value);
      if (number.value === '' || Number.isNaN(value)) {
        number.value = toNumber(slider.value);
        return;
      }
      if (control.valueType === 'int' || isPercent) value = Math.round(value) / scale;
      onChange(Math.min(Math.max(value, control.minValue), control.maxValue));
    });
    return value => {
      slider.value = value;
      number.value = toNumber(value);
    };
  }
}
