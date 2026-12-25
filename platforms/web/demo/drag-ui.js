const SCROLL_EDGE = 80;   // px
const SCROLL_SPEED = 12;  // px per frame

/**
 * Adds a handle to a panel to drag it up and down among its siblings.
 * @param {!Element} panel
 */
export function addDragHandle(panel) {
  const handle = document.createElement('div');
  handle.className = 'drag-handle';
  handle.title = 'Drag to Reorder';
  handle.innerHTML = '<i class="material-icons">drag_indicator</i>';
  panel.appendChild(handle);

  let pointerId = null;
  let pointerY = 0;
  let grabY = 0;  // of the pointer in the panel

  const move = () => {
    const parent = panel.parentElement;
    const parentTop = parent.getBoundingClientRect().top;
    const getTop = element => element.offsetTop - parent.offsetTop;
    const maxTop = parent.lastElementChild.offsetTop + parent.lastElementChild.offsetHeight -
        parent.offsetTop - panel.offsetHeight;
    const top = Math.min(Math.max(pointerY - grabY - parentTop, 0), maxTop);

    // Swap once the panel gets closer to its new place. Move the siblings instead of the panel,
    // since the panel would lose the pointer otherwise.
    for (let previous;
         (previous = panel.previousElementSibling) && 2 * top < getTop(previous) + getTop(panel);) {
      panel.after(previous);
    }
    for (let next; (next = panel.nextElementSibling) &&
         2 * top > getTop(panel) + getTop(next) + next.offsetHeight - panel.offsetHeight;) {
      panel.before(next);
    }
    panel.style.transform = `translateY(${top - getTop(panel)}px)`;
  };

  const update = () => {
    if (pointerId === null || !panel.isConnected) return;
    if (pointerY < SCROLL_EDGE) {
      scrollBy(0, -SCROLL_SPEED);
    } else if (pointerY > innerHeight - SCROLL_EDGE) {
      scrollBy(0, SCROLL_SPEED);
    }
    move();
    requestAnimationFrame(update);
  };

  handle.addEventListener('pointerdown', e => {
    if (e.button !== 0 || pointerId !== null) return;
    handle.setPointerCapture(e.pointerId);
    pointerId = e.pointerId;
    pointerY = e.clientY;
    grabY = e.clientY - panel.getBoundingClientRect().top;
    panel.classList.add('dragging');
    requestAnimationFrame(update);
  });
  handle.addEventListener('pointermove', e => {
    if (e.pointerId === pointerId) pointerY = e.clientY;
  });
  handle.addEventListener('lostpointercapture', e => {
    if (e.pointerId !== pointerId) return;
    move();
    pointerId = null;
    panel.classList.remove('dragging');
    panel.style.transform = '';
  });
}
