import { useCallback, useEffect, useRef } from 'react';
import { message } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { getOperatingSystem } from '@/lib/browser.ts';
import { getAppliedCapabilities, subscribeCapabilities } from '@/lib/hid-capabilities.ts';
import { KeyboardReport } from '@/lib/keyboard.ts';
import { isModifier, isUnsendableKey, setKeyboardMaxUsage } from '@/lib/keymap';
import { handledByLocalControl, watchLocalFocus } from '@/lib/local-focus.ts';
import { client, MessageEvent } from '@/lib/websocket.ts';
import { agentTakeoverStateAtom } from '@/jotai/agent.ts';
import { isKeyboardEnableAtom } from '@/jotai/keyboard.ts';

import { Recorder } from './recorder.tsx';
import { useAltGr } from './useAltGr.ts';
import { useClipboardKeys } from './useClipboardKeys.ts';
import { useLeaderKey } from './useLeaderKey.ts';
import { normalizeKeyCode } from './utils.ts';

function sendReport(report: Uint8Array) {
  const data = new Uint8Array([MessageEvent.Keyboard, ...report]);
  client.send(data);
}

export const Keyboard = () => {
  const os = getOperatingSystem();

  const isKeyboardEnabled = useAtomValue(isKeyboardEnableAtom);
  const agentTakeoverState = useAtomValue(agentTakeoverStateAtom);

  const { t } = useTranslation();
  const keyboardRef = useRef(new KeyboardReport());
  const pressedKeys = useRef(new Set<string>());
  const isComposing = useRef(false);
  // Keys of the HID-only profile's missing range, each reported once.
  const reportedUnsendable = useRef(new Set<string>());

  // The keys the applied USB profile's keyboard takes, kept current for every
  // viewer by lib/hid-capabilities.
  useEffect(() => {
    function update() {
      const capabilities = getAppliedCapabilities();
      if (capabilities) setKeyboardMaxUsage(capabilities.keyboardMaxUsage);
    }
    update();
    return subscribeCapabilities(update);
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

  // Copy and paste through this browser's clipboard, where the program on the
  // computer allows it.
  const clipboardKeys = useClipboardKeys(os === 'macOS', pressedKeys, sendKeyEvent);

  useEffect(() => {
    if (!agentTakeoverState.active) {
      return;
    }

    isComposing.current = false;
    pressedKeys.current.clear();
    clipboardKeys.reset();
    leaderKeyRef.current.reset();
    altGrRef.current.reset();
    sendReport(keyboardRef.current.reset());
  }, [agentTakeoverState.active, clipboardKeys]);

  // A control of this interface reached with the keyboard keeps its keys
  // (lib/local-focus.ts). Watched for as long as the console is open: the
  // focus may be reached while the remote keyboard is locked by a menu.
  const localFocus = useRef<ReturnType<typeof watchLocalFocus> | null>(null);
  useEffect(() => {
    const watch = watchLocalFocus(document);
    localFocus.current = watch;
    return () => {
      localFocus.current = null;
      watch.dispose();
    };
  }, []);

  useEffect(() => {
    document.addEventListener('keydown', handleKeyDown);
    document.addEventListener('keyup', handleKeyUp);
    document.addEventListener('compositionstart', handleCompositionStart);
    document.addEventListener('compositionend', handleCompositionEnd);
    window.addEventListener('blur', handleBlur);
    document.addEventListener('visibilitychange', handleVisibilityChange);
    // Clipboard requests do not go through the input socket. Drop a pending
    // paste and its held keys as soon as this tab gives up control.
    const unsubscribe = client.subscribeControlStatus(() => {
      if (!client.getControlEnabled()) releaseKeys();
    });

    function handleKeyDown(event: KeyboardEvent) {
      if (!isKeyboardEnabled || !client.getControlEnabled()) return;
      if (isComposing.current || event.isComposing) return;
      if (localFocus.current?.active() || handledByLocalControl(event)) return;

      const code = normalizeKeyCode(event, os);
      // Not prevented: the browser brings its clipboard with the paste event.
      const pasting =
        !leaderKeyRef.current.recordMode &&
        clipboardKeys.paste(event, code, {
          down: (later) => pressKey(later, event.timeStamp),
          up: releaseKey
        });
      if (!pasting) event.preventDefault();
      event.stopPropagation();
      if (pasting || clipboardKeys.hold('keydown', event, code)) return;
      pressKey(code, event.timeStamp, event.repeat);
    }

    function pressKey(code: string, timeStamp: number, repeat = false) {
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

      if (clipboardKeys.press(code, repeat)) return;

      // Handle AltGr key
      altGrRef.current.handleKeyDown(code, timeStamp);

      pressedKeys.current.add(code);
      sendKeyEvent('keydown', code);
    }

    function handleKeyUp(event: KeyboardEvent) {
      if (!isKeyboardEnabled || !client.getControlEnabled()) return;
      const code = normalizeKeyCode(event, os);
      if (!code) return;
      // IME must not swallow the release of a key sent before composition.
      // Ignore composition-only keys while retaining leader and AltGr handling.
      if ((isComposing.current || event.isComposing) && !pressedKeys.current.has(code)) return;
      // A key that went to the host is released there, wherever the focus is now.
      if (localFocus.current?.active() && !pressedKeys.current.has(code)) return;

      event.preventDefault();
      event.stopPropagation();
      if (clipboardKeys.hold('keyup', event, code)) return;
      releaseKey(code);
    }

    function releaseKey(code: string) {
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
      clipboardKeys.reset();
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
      unsubscribe();
      document.removeEventListener('keydown', handleKeyDown);
      document.removeEventListener('keyup', handleKeyUp);
      document.removeEventListener('compositionstart', handleCompositionStart);
      document.removeEventListener('compositionend', handleCompositionEnd);
      window.removeEventListener('blur', handleBlur);
      document.removeEventListener('visibilitychange', handleVisibilityChange);

      releaseKeys();
    };
  }, [clipboardKeys, isKeyboardEnabled, os, sendKeyEvent, t]);

  return (
    <>
      <Recorder recordMode={leaderKey.recordMode} recordedKeys={leaderKey.recordedKeys} />
    </>
  );
};
