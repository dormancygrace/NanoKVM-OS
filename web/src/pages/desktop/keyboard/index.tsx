import { useCallback, useEffect, useRef } from 'react';
import { message } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { getCapabilities } from '@/api/hid.ts';
import { usbCompositionChangedEvent } from '@/api/virtual-device.ts';
import { getOperatingSystem } from '@/lib/browser.ts';
import { KeyboardReport } from '@/lib/keyboard.ts';
import { isModifier, isUnsendableKey, setKeyboardMaxUsage } from '@/lib/keymap';
import { client, MessageEvent } from '@/lib/websocket.ts';
import { isKeyboardEnableAtom } from '@/jotai/keyboard.ts';
import { picoclawTakeoverStateAtom } from '@/jotai/picoclaw.ts';

import { Recorder } from './recorder.tsx';
import { useAltGr } from './useAltGr.ts';
import { useLeaderKey } from './useLeaderKey.ts';
import { normalizeKeyCode } from './utils.ts';

function sendReport(report: Uint8Array) {
  const data = new Uint8Array([MessageEvent.Keyboard, ...report]);
  client.send(data);
}

export const Keyboard = () => {
  const os = getOperatingSystem();

  const isKeyboardEnabled = useAtomValue(isKeyboardEnableAtom);
  const picoclawTakeoverState = useAtomValue(picoclawTakeoverStateAtom);

  const { t } = useTranslation();
  const keyboardRef = useRef(new KeyboardReport());
  const pressedKeys = useRef(new Set<string>());
  const isComposing = useRef(false);
  // Keys of the HID-only profile's missing range, each reported once.
  const reportedUnsendable = useRef(new Set<string>());

  // The keys the USB profile's keyboard takes: read again when the profile
  // changes or the connection comes back (the device may have restarted with
  // another profile). Only the latest answer counts.
  useEffect(() => {
    let generation = 0;
    function refresh() {
      const current = ++generation;
      getCapabilities()
        .then((rsp) => {
          if (current === generation && rsp.code === 0) {
            setKeyboardMaxUsage(rsp.data.keyboardMaxUsage);
          }
        })
        .catch(() => {});
    }
    function connectionChanged() {
      if (client.getConnectionStatus() === 'connected') refresh();
    }

    refresh();
    const unsubscribe = client.subscribeConnectionStatus(connectionChanged);
    window.addEventListener('nanokvm:usb-updated', refresh);
    window.addEventListener(usbCompositionChangedEvent, refresh);
    return () => {
      generation++;
      unsubscribe();
      window.removeEventListener('nanokvm:usb-updated', refresh);
      window.removeEventListener(usbCompositionChangedEvent, refresh);
    };
  }, []);

  // Send key event helper
  const sendKeyEvent = useCallback((type: 'keydown' | 'keyup', code: string) => {
    const kb = keyboardRef.current;
    const report = type === 'keydown' ? kb.keyDown(code) : kb.keyUp(code);
    sendReport(report);
  }, []);

  // Init leader key handler
  const leaderKey = useLeaderKey(pressedKeys, sendKeyEvent);
  const leaderKeyRef = useRef(leaderKey);
  leaderKeyRef.current = leaderKey;

  // Init AltGr key handler
  const altGr = useAltGr(os, pressedKeys, sendKeyEvent);
  const altGrRef = useRef(altGr);
  altGrRef.current = altGr;

  useEffect(() => {
    if (!picoclawTakeoverState.active) {
      return;
    }

    isComposing.current = false;
    pressedKeys.current.clear();
    leaderKeyRef.current.reset();
    altGrRef.current.reset();
    sendReport(keyboardRef.current.reset());
  }, [picoclawTakeoverState.active]);

  useEffect(() => {
    document.addEventListener('keydown', handleKeyDown);
    document.addEventListener('keyup', handleKeyUp);
    document.addEventListener('compositionstart', handleCompositionStart);
    document.addEventListener('compositionend', handleCompositionEnd);
    window.addEventListener('blur', handleBlur);
    document.addEventListener('visibilitychange', handleVisibilityChange);

    function handleKeyDown(event: KeyboardEvent) {
      if (!isKeyboardEnabled) return;
      if (isComposing.current || event.isComposing) return;

      event.preventDefault();
      event.stopPropagation();

      const code = normalizeKeyCode(event, os);
      if (!code || pressedKeys.current.has(code)) return;

      if (isUnsendableKey(code)) {
        if (!reportedUnsendable.current.has(code)) {
          reportedUnsendable.current.add(code);
          void message.info(t('keyboard.unsendableKey', { key: code }));
        }
        return;
      }

      if (code === 'CapsLock' && os === 'macOS') {
        sendKeyEvent('keydown', code);
        sendKeyEvent('keyup', code);
        return;
      }

      // Handle leader key
      const leaderHandled = leaderKeyRef.current.handleKeyDown(code);
      if (leaderHandled) {
        return;
      }

      // Handle AltGr key
      altGrRef.current.handleKeyDown(code, event.timeStamp);

      pressedKeys.current.add(code);
      sendKeyEvent('keydown', code);
    }

    function handleKeyUp(event: KeyboardEvent) {
      if (!isKeyboardEnabled) return;
      const code = normalizeKeyCode(event, os);
      if (!code) return;
      // IME must not swallow the release of a key sent before composition.
      // Ignore composition-only keys while retaining leader and AltGr handling.
      if ((isComposing.current || event.isComposing) && !pressedKeys.current.has(code)) return;

      event.preventDefault();
      event.stopPropagation();

      if (code === 'CapsLock' && os === 'macOS') {
        sendKeyEvent('keydown', code);
        sendKeyEvent('keyup', code);
        return;
      }

      // Handle leader key release
      const leaderHandled = leaderKeyRef.current.handleKeyUp(code);
      if (leaderHandled) {
        return;
      }

      // Handle AltGr key release
      const altGrHandled = altGrRef.current.handleKeyUp(code);
      if (altGrHandled) {
        return;
      }

      // Release Meta combinations (macOS compatibility)
      if (code === 'MetaLeft' || code === 'MetaRight') {
        releaseMetaCombinations();
      }

      pressedKeys.current.delete(code);
      sendKeyEvent('keyup', code);
    }

    function handleCompositionStart() {
      isComposing.current = true;
    }

    function handleCompositionEnd() {
      isComposing.current = false;
    }

    function handleBlur() {
      releaseKeys();
    }

    function handleVisibilityChange() {
      if (document.hidden) {
        releaseKeys();
      }
    }

    function releaseMetaCombinations() {
      const keysToRelease = Array.from(pressedKeys.current).filter((code) => !isModifier(code));
      for (const key of keysToRelease) {
        sendKeyEvent('keyup', key);
        pressedKeys.current.delete(key);
      }
    }

    function releaseKeys() {
      isComposing.current = false;
      pressedKeys.current.forEach((code) => {
        sendKeyEvent('keyup', code);
      });
      pressedKeys.current.clear();

      leaderKeyRef.current.reset();
      altGrRef.current.reset();

      const report = keyboardRef.current.reset();
      sendReport(report);
    }

    return () => {
      document.removeEventListener('keydown', handleKeyDown);
      document.removeEventListener('keyup', handleKeyUp);
      document.removeEventListener('compositionstart', handleCompositionStart);
      document.removeEventListener('compositionend', handleCompositionEnd);
      window.removeEventListener('blur', handleBlur);
      document.removeEventListener('visibilitychange', handleVisibilityChange);

      releaseKeys();
    };
  }, [isKeyboardEnabled, os, sendKeyEvent, t]);

  return (
    <>
      <Recorder recordMode={leaderKey.recordMode} recordedKeys={leaderKey.recordedKeys} />
    </>
  );
};
