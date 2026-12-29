import { useEffect, useRef } from 'react';
import { useAtomValue } from 'jotai';

import { resolveInputAdapter } from '@/lib/input-adapter.ts';
import { absoluteCoordinate, MouseReportAbsolute } from '@/lib/mouse.ts';
import { client, MessageEvent } from '@/lib/websocket.ts';
import { inputAdapterAtom, scrollDirectionAtom, scrollIntervalAtom } from '@/jotai/mouse.ts';
import { inputRegionAtom, resolutionAtom } from '@/jotai/screen.ts';

import {
  FrameContent,
  fullFrameContent,
  getConfiguredFrameContent,
  getMediaSize,
  getRenderedMediaRect,
  MediaSize
} from '../screen/geometry.ts';
import { viewGestureEvent } from '../screen/two-fingers.ts';
import { createTouchChord } from './touch-chord.ts';
import { MouseAbsoluteEvent } from './types.ts';

enum MouseButton {
  Left = 0,
  Middle = 1,
  Right = 2,
  Back = 3,
  Forward = 4
}

export const Absolute = () => {
  const resolution = useAtomValue(resolutionAtom);
  const inputRegion = useAtomValue(inputRegionAtom);
  const scrollDirection = useAtomValue(scrollDirectionAtom);
  const scrollInterval = useAtomValue(scrollIntervalAtom);
  const inputAdapter = useAtomValue(inputAdapterAtom);
  const enableTouchInput = resolveInputAdapter(inputAdapter, 'absolute') === 'touchpad';

  const mouseRef = useRef(new MouseReportAbsolute());
  // The last position sent; null until the first one. Every absolute report moves
  // the computer's pointer, so none goes out before the position is known.
  const lastPosRef = useRef<{ x: number; y: number } | null>(null);
  const lastScrollTimeRef = useRef(0);

  // For touch events
  const longPressTimerRef = useRef<ReturnType<typeof setTimeout> | null>(null);
  const isLongPressRef = useRef(false);
  const hasMoveRef = useRef(false);
  const isDraggingRef = useRef(false);
  const isMultiTouchRef = useRef(false);
  const isTouchActiveRef = useRef(false);
  const pressedButtonRef = useRef<MouseButton | null>(null);
  const touchStartPosRef = useRef({ x: 0, y: 0 });
  const lastTapTimeRef = useRef(0);
  const lastTapPosRef = useRef({ x: 0, y: 0 });
  const isDoubleTapCandidateRef = useRef(false);
  const doubleTapDragArmedUntilRef = useRef(0);

  const TAP_THRESHOLD = 8;
  const DRAG_THRESHOLD = 10;
  const DOUBLE_TAP_DELAY = 400;
  const DOUBLE_TAP_DRAG_WINDOW = 800;
  const DOUBLE_TAP_DISTANCE = 24;

  useEffect(() => {
    const screen = document.getElementById('screen');
    if (!screen) return;
    const target = screen;
    // The bars beside the picture belong to a gesture too: on an upright phone
    // they take most of the console.
    const touchArea = document.getElementById('screen-container') ?? target;
    const mouse = mouseRef.current;
    const previousTouchAction = target.style.touchAction;
    const pressedMouseButtons = new Set<number>();
    const touchChord = createTouchChord();
    let pendingMove: { x: number; y: number } | null = null;
    let moveFrame: number | null = null;

    target.addEventListener('mousedown', handleMouseDown);
    target.addEventListener('mouseup', handleMouseUp);
    target.addEventListener('mousemove', handleMouseMove);
    target.addEventListener('wheel', handleWheel);
    target.addEventListener('click', disableEvent);
    target.addEventListener('contextmenu', disableEvent);
    window.addEventListener('mouseup', handleMouseUpOutside, true);
    window.addEventListener('blur', releasePressedButtons);
    window.addEventListener('pagehide', releasePressedButtons);
    document.addEventListener('visibilitychange', handleVisibilityChange);

    const touchOptions: AddEventListenerOptions = { passive: false };
    if (enableTouchInput) {
      target.style.touchAction = 'none';
      touchArea.addEventListener(viewGestureEvent, touchChord.reset);
      touchArea.addEventListener('touchstart', handleTouchStart, touchOptions);
      touchArea.addEventListener('touchmove', handleTouchMove, touchOptions);
      touchArea.addEventListener('touchend', handleTouchEnd, touchOptions);
      touchArea.addEventListener('touchcancel', handleTouchCancel, touchOptions);
      window.addEventListener('blur', releaseTouchState);
      window.addEventListener('pagehide', releaseTouchState);
    }

    // Mouse event handler
    function handleMouseEvent(event: MouseAbsoluteEvent) {
      if (event.type === 'move') lastPosRef.current = { x: event.x, y: event.y };
      const position = lastPosRef.current;
      if (!position) return;

      switch (event.type) {
        case 'mousedown':
          mouse.buttonDown(event.button);
          break;
        case 'mouseup':
          mouse.buttonUp(event.button);
          break;
        case 'wheel':
          sendReport(mouse.buildReport(position.x, position.y, event.deltaY, event.deltaX));
          return;
      }

      sendReport(mouse.buildReport(position.x, position.y));
    }

    function sendReport(report: Uint8Array) {
      const data = new Uint8Array([MessageEvent.Mouse, ...report]);
      client.send(data);
    }

    // Releases the buttons still held. Without one there is nothing to release,
    // and a report would only pull back a pointer moved by something else since.
    function releaseButtons() {
      if (!lastPosRef.current || !mouse.pressed) return;
      sendReport(mouse.reset(lastPosRef.current.x, lastPosRef.current.y));
    }

    // Mouse down event
    function handleMouseDown(e: MouseEvent) {
      disableEvent(e);
      // The picture can move or resize under a stationary pointer.
      const position = getCoordinate(e);
      if (!position) return;

      flushMouseMove();
      lastPosRef.current = position;
      pressedMouseButtons.add(e.button);
      handleMouseEvent({ type: 'mousedown', button: e.button });
    }

    // Mouse up event
    function handleMouseUp(e: MouseEvent) {
      disableEvent(e);
      const position = getCoordinate(e);
      if (!position && !pressedMouseButtons.has(e.button)) return;

      flushMouseMove();
      if (position) lastPosRef.current = position;
      pressedMouseButtons.delete(e.button);
      handleMouseEvent({ type: 'mouseup', button: e.button });
    }

    // A button released over the menu, a panel or outside the browser.
    function handleMouseUpOutside(e: MouseEvent) {
      if (target.contains(e.target as Node) || !pressedMouseButtons.has(e.button)) return;
      flushMouseMove();
      pressedMouseButtons.delete(e.button);
      handleMouseEvent({ type: 'mouseup', button: e.button });
    }

    // Focus or the page lost while a button is down: its release never comes.
    function releasePressedButtons() {
      if (pressedMouseButtons.size === 0) return;
      pressedMouseButtons.clear();
      releaseButtons();
    }

    function handleVisibilityChange() {
      if (document.visibilityState === 'hidden') releasePressedButtons();
    }

    // Mouse move event
    function handleMouseMove(e: MouseEvent) {
      disableEvent(e);
      const coordinate = getCoordinate(e);
      if (!coordinate) {
        return;
      }

      const { x, y } = coordinate;
      queueMouseMove(x, y);
    }

    // Mouse wheel event
    function handleWheel(e: WheelEvent) {
      disableEvent(e);

      if (e.deltaY === 0 && e.deltaX === 0) return;
      const position = getCoordinate(e);
      if (!position) return;

      const currentTime = Date.now();
      if (currentTime - lastScrollTimeRef.current < scrollInterval) {
        return;
      }

      flushMouseMove();
      lastPosRef.current = position;
      const deltaY = Math.sign(e.deltaY) * scrollDirection;
      // HID Wheel positive is up; AC Pan positive is right.
      const deltaX = -Math.sign(e.deltaX) * scrollDirection;
      handleMouseEvent({ type: 'wheel', deltaX, deltaY });
      lastScrollTimeRef.current = currentTime;
    }

    // Mouse touch start event
    function handleTouchStart(e: TouchEvent) {
      disableEvent(e);

      if (e.touches.length === 0) {
        return;
      }

      const touch = e.touches[0];

      if (!getCorrectedCoords(touch.clientX, touch.clientY)) {
        isTouchActiveRef.current = false;
        isMultiTouchRef.current = e.touches.length > 1;
        hasMoveRef.current = true;
        clearLongPressTimer();
        releasePressedButton();
        isDoubleTapCandidateRef.current = false;
        doubleTapDragArmedUntilRef.current = 0;
        touchChord.reset();
        return;
      }

      isTouchActiveRef.current = true;

      if (e.touches.length > 1) {
        // A held first finger plus a quick second-finger tap is a right click.
        // Do not duplicate a long-press click or turn an active drag into a click.
        touchChord.start(
          Array.from(e.touches),
          Date.now(),
          !isLongPressRef.current && !isDraggingRef.current
        );
        isMultiTouchRef.current = true;
        hasMoveRef.current = true;
        clearLongPressTimer();
        releasePressedButton();
        isDoubleTapCandidateRef.current = false;
        doubleTapDragArmedUntilRef.current = 0;
        lastTapTimeRef.current = 0;
        return;
      }

      const currentTime = Date.now();
      const tapDistance = Math.hypot(
        touch.clientX - lastTapPosRef.current.x,
        touch.clientY - lastTapPosRef.current.y
      );
      isDoubleTapCandidateRef.current =
        (currentTime - lastTapTimeRef.current <= DOUBLE_TAP_DELAY &&
          tapDistance <= DOUBLE_TAP_DISTANCE) ||
        (currentTime <= doubleTapDragArmedUntilRef.current && tapDistance <= DOUBLE_TAP_DISTANCE);

      // Reset states
      touchChord.reset();
      isLongPressRef.current = false;
      hasMoveRef.current = false;
      isDraggingRef.current = false;
      isMultiTouchRef.current = false;
      releasePressedButton();
      touchStartPosRef.current = { x: touch.clientX, y: touch.clientY };

      clearLongPressTimer();

      const coordinate = getCoordinate(touch);
      if (coordinate) {
        handleMouseEvent({ type: 'move', x: coordinate.x, y: coordinate.y });
      }

      // Start long press
      if (!isDoubleTapCandidateRef.current) {
        longPressTimerRef.current = setTimeout(() => {
          isLongPressRef.current = true;
          pressedButtonRef.current = MouseButton.Right;
          if (navigator.vibrate) {
            navigator.vibrate(50);
          }

          handleMouseEvent({ type: 'mousedown', button: MouseButton.Right });
        }, 800);
      }
    }

    // Mouse touch move event
    function handleTouchMove(e: TouchEvent) {
      disableEvent(e);

      if (e.touches.length === 0) {
        return;
      }
      if (!isTouchActiveRef.current) {
        return;
      }
      const touch = e.touches[0];
      const coordinate = getCoordinate(touch);

      if (!coordinate) {
        touchChord.reset();
        hasMoveRef.current = true;
        clearLongPressTimer();
        releasePressedButton();
        isDoubleTapCandidateRef.current = false;
        return;
      }

      // Handle two-finger scroll first
      if (e.touches.length > 1) {
        isMultiTouchRef.current = true;
        hasMoveRef.current = true;
        clearLongPressTimer();
        releasePressedButton();

        const delta = touchChord.move(Array.from(e.touches));
        const currentTime = Date.now();
        if (!delta || currentTime - lastScrollTimeRef.current < scrollInterval) return;
        handleMouseEvent({
          type: 'wheel',
          deltaY: delta.y * scrollDirection,
          deltaX: -delta.x * scrollDirection
        });
        lastScrollTimeRef.current = currentTime;
        return;
      }

      if (isMultiTouchRef.current) {
        return;
      }

      const deltaX = touch.clientX - touchStartPosRef.current.x;
      const deltaY = touch.clientY - touchStartPosRef.current.y;
      const distance = Math.hypot(deltaX, deltaY);

      if (distance > TAP_THRESHOLD) {
        hasMoveRef.current = true;
        clearLongPressTimer();
      }

      if (
        isDoubleTapCandidateRef.current &&
        distance > DRAG_THRESHOLD &&
        !isDraggingRef.current &&
        !isLongPressRef.current &&
        coordinate !== null
      ) {
        isDraggingRef.current = true;
        pressedButtonRef.current = MouseButton.Left;
        handleMouseEvent({ type: 'mousedown', button: MouseButton.Left });
      }

      if (!isDoubleTapCandidateRef.current || isDraggingRef.current || isLongPressRef.current) {
        if (coordinate !== null) {
          handleMouseEvent({ type: 'move', x: coordinate.x, y: coordinate.y });
        }
      }
    }

    // Mouse touch end event
    function handleTouchEnd(e: TouchEvent) {
      disableEvent(e);

      if (!isTouchActiveRef.current) {
        if (e.touches.length === 0) {
          isTouchActiveRef.current = false;
          isMultiTouchRef.current = false;
        }
        return;
      }

      if (
        isMultiTouchRef.current &&
        touchChord.end(Array.from(e.touches), Array.from(e.changedTouches), Date.now())
      ) {
        flushMouseMove();
        handleMouseEvent({ type: 'mousedown', button: MouseButton.Right });
        handleMouseEvent({ type: 'mouseup', button: MouseButton.Right });
      }
      if (e.touches.length > 0) {
        isMultiTouchRef.current = true;
        return;
      }

      clearLongPressTimer();

      const endTouch = e.changedTouches[0];
      const isTap =
        !isMultiTouchRef.current &&
        !hasMoveRef.current &&
        !isLongPressRef.current &&
        !isDraggingRef.current &&
        !!endTouch &&
        !!getCorrectedCoords(endTouch.clientX, endTouch.clientY);

      if (isTap) {
        handleMouseEvent({ type: 'mousedown', button: MouseButton.Left });
        handleMouseEvent({ type: 'mouseup', button: MouseButton.Left });
        const currentTime = Date.now();
        lastTapTimeRef.current = currentTime;
        lastTapPosRef.current = { x: endTouch.clientX, y: endTouch.clientY };
        if (isDoubleTapCandidateRef.current) {
          doubleTapDragArmedUntilRef.current = currentTime + DOUBLE_TAP_DRAG_WINDOW;
        }
      } else if (pressedButtonRef.current !== null) {
        flushMouseMove();
        releasePressedButton();
        doubleTapDragArmedUntilRef.current = 0;
      }

      isLongPressRef.current = false;
      hasMoveRef.current = false;
      isDraggingRef.current = false;
      isMultiTouchRef.current = false;
      isTouchActiveRef.current = false;
      isDoubleTapCandidateRef.current = false;
    }

    // Mouse touch cancel event
    function handleTouchCancel(e: TouchEvent) {
      disableEvent(e);
      touchChord.reset();

      clearLongPressTimer();

      releasePressedButton();

      isLongPressRef.current = false;
      hasMoveRef.current = false;
      isDraggingRef.current = false;
      isMultiTouchRef.current = false;
      isTouchActiveRef.current = false;
      pressedButtonRef.current = null;
      isDoubleTapCandidateRef.current = false;
      doubleTapDragArmedUntilRef.current = 0;
      lastTapTimeRef.current = 0;
    }

    // get mouse coordinate
    function getCoordinate(event: MouseEvent | Touch): { x: number; y: number } | null {
      const correctedCoords = getCorrectedCoords(event.clientX, event.clientY);
      if (!correctedCoords) {
        return null;
      }

      const { x, y } = correctedCoords;

      return { x: absoluteCoordinate(x), y: absoluteCoordinate(y) };
    }

    function getCorrectedCoords(clientX: number, clientY: number): { x: number; y: number } | null {
      const viewport = target.parentElement;
      if (viewport?.id === 'screen-viewport' && viewport.dataset.cropped === 'true') {
        const viewportRect = viewport.getBoundingClientRect();
        if (
          viewportRect.width <= 0 ||
          viewportRect.height <= 0 ||
          clientX < viewportRect.left ||
          clientX > viewportRect.right ||
          clientY < viewportRect.top ||
          clientY > viewportRect.bottom
        ) {
          return null;
        }

        return {
          x: (clientX - viewportRect.left) / viewportRect.width,
          y: (clientY - viewportRect.top) / viewportRect.height
        };
      }

      const rect = target.getBoundingClientRect();
      if (rect.width <= 0 || rect.height <= 0) {
        return null;
      }

      const mediaSize =
        getMediaSize(target) ||
        (resolution && resolution.width > 0 && resolution.height > 0 ? resolution : null);
      if (!mediaSize) {
        const x = (clientX - rect.left) / rect.width;
        const y = (clientY - rect.top) / rect.height;
        return { x, y };
      }

      const renderedMediaRect = getRenderedMediaRect(rect, mediaSize);
      const frameContent = getEffectiveFrameContent(mediaSize);
      const frameScaleX = renderedMediaRect.width / mediaSize.width;
      const frameScaleY = renderedMediaRect.height / mediaSize.height;
      const contentLeft = renderedMediaRect.left + frameContent.left * frameScaleX;
      const contentTop = renderedMediaRect.top + frameContent.top * frameScaleY;
      const contentWidth = frameContent.width * frameScaleX;
      const contentHeight = frameContent.height * frameScaleY;

      if (
        clientX < contentLeft ||
        clientX > contentLeft + contentWidth ||
        clientY < contentTop ||
        clientY > contentTop + contentHeight
      ) {
        return null;
      }

      const x = (clientX - contentLeft) / contentWidth;
      const y = (clientY - contentTop) / contentHeight;

      return { x, y };
    }

    function getEffectiveFrameContent(mediaSize: MediaSize): FrameContent {
      return (
        (inputRegion && getConfiguredFrameContent(inputRegion, mediaSize)) ||
        fullFrameContent(mediaSize)
      );
    }

    function queueMouseMove(x: number, y: number) {
      pendingMove = { x, y };
      if (moveFrame !== null) {
        return;
      }

      moveFrame = requestAnimationFrame(() => {
        moveFrame = null;
        flushMouseMove();
      });
    }

    function flushMouseMove() {
      if (moveFrame !== null) {
        cancelAnimationFrame(moveFrame);
        moveFrame = null;
      }
      if (pendingMove === null) {
        return;
      }

      const move = pendingMove;
      pendingMove = null;
      handleMouseEvent({ type: 'move', x: move.x, y: move.y });
    }

    function clearLongPressTimer() {
      if (longPressTimerRef.current) {
        clearTimeout(longPressTimerRef.current);
        longPressTimerRef.current = null;
      }
    }

    function releasePressedButton() {
      if (pressedButtonRef.current === null) {
        return;
      }

      flushMouseMove();
      handleMouseEvent({ type: 'mouseup', button: pressedButtonRef.current });
      pressedButtonRef.current = null;
      isDraggingRef.current = false;
      isLongPressRef.current = false;
    }

    function releaseTouchState() {
      touchChord.reset();
      lastTapTimeRef.current = 0;
      doubleTapDragArmedUntilRef.current = 0;
      clearLongPressTimer();
      releasePressedButton();
      isLongPressRef.current = false;
      hasMoveRef.current = false;
      isDraggingRef.current = false;
      isMultiTouchRef.current = false;
      isTouchActiveRef.current = false;
      isDoubleTapCandidateRef.current = false;
    }

    return () => {
      if (moveFrame !== null) {
        cancelAnimationFrame(moveFrame);
      }
      releaseButtons();
      target.removeEventListener('mousemove', handleMouseMove);
      target.removeEventListener('mousedown', handleMouseDown);
      target.removeEventListener('mouseup', handleMouseUp);
      target.removeEventListener('wheel', handleWheel);
      target.removeEventListener('click', disableEvent);
      target.removeEventListener('contextmenu', disableEvent);
      window.removeEventListener('mouseup', handleMouseUpOutside, true);
      window.removeEventListener('blur', releasePressedButtons);
      window.removeEventListener('pagehide', releasePressedButtons);
      document.removeEventListener('visibilitychange', handleVisibilityChange);
      if (enableTouchInput) {
        target.style.touchAction = previousTouchAction;
        touchArea.removeEventListener(viewGestureEvent, touchChord.reset);
        touchArea.removeEventListener('touchstart', handleTouchStart, touchOptions.capture);
        touchArea.removeEventListener('touchmove', handleTouchMove, touchOptions.capture);
        touchArea.removeEventListener('touchend', handleTouchEnd, touchOptions.capture);
        touchArea.removeEventListener('touchcancel', handleTouchCancel, touchOptions.capture);
        window.removeEventListener('blur', releaseTouchState);
        window.removeEventListener('pagehide', releaseTouchState);
        releaseTouchState();
      }
    };
  }, [enableTouchInput, inputRegion, resolution, scrollDirection, scrollInterval]);

  // disable default events
  function disableEvent(event: Event) {
    event.preventDefault();
    event.stopPropagation();
  }

  return <></>;
};
