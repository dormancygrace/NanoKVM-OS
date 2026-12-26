import { useEffect, useMemo, useRef, type MutableRefObject } from 'react';
import { message } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import {
  clipboardAction,
  computerModifiers,
  differentKeys,
  pastedKind,
  tapKeys,
  type ClipboardAction
} from '@/lib/clipboard-keys.ts';
import { clipboardBytes, maxClipboardBytes, maxLongTextBytes } from '@/lib/computer-agent.ts';
import { maxComputerFiles } from '@/lib/computer-files.ts';
import { isModifier } from '@/lib/keymap';
import { clipboardKeysAtom, clipboardKeysConvertedAtom } from '@/jotai/clipboard-keys.ts';
import { useClipboardProblem } from '@/hooks/useClipboardProblem.ts';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import {
  bringFromComputer,
  putFiles,
  putText,
  watchOwnClipboard,
  type PutResult
} from '@/hooks/useComputerClipboard.ts';
import { dismissComputerTransfer } from '@/hooks/useComputerTransfer.ts';

type KeyType = 'keydown' | 'keyup';
type Keys = { down: (code: string) => void; up: (code: string) => void };

// How long the browser may take to say what is pasted. It says nothing when
// its clipboard is empty.
const pasteEventMs = 150;
// How long the keys pressed after a paste wait for the text to get there.
const holdMs = 3000;
// How long the computer may take to copy.
const copyMs = 1500;

type Pasted = { files: File[]; text: string; folders: boolean };

function readPaste(data: DataTransfer): Pasted {
  const items = [...data.items].filter((item) => item.kind === 'file');
  const files = items
    .filter((item) => !item.webkitGetAsEntry?.()?.isDirectory)
    .flatMap((item) => item.getAsFile() ?? []);
  const text = data.getData('text/plain');
  const kind = pastedKind(items.length, text, data.types);
  return {
    files: kind === 'files' ? files : [],
    text: kind === 'text' ? text : '',
    folders: kind === 'files' && files.length < items.length
  };
}

// Waits for the paste event of the key that is being pressed. Safari fires
// it only where text can be edited, so an invisible place for it has the
// focus meanwhile. Not a text area: that is a control with keys of its own
// (lib/local-focus.ts). A button that had the focus from a click does not get
// it back: after a key press that would count as reached with the keyboard,
// and the button would take the keys meant for the host.
function pasteEvent(): Promise<Pasted | undefined> {
  return new Promise((resolve) => {
    const place = document.createElement('div');
    place.contentEditable = 'true';
    place.setAttribute('aria-hidden', 'true');
    place.style.cssText = 'position:fixed;left:-9999px;top:0;width:1px;height:1px';
    document.body.appendChild(place);
    place.focus({ preventScroll: true });
    const end = (pasted?: Pasted) => {
      clearTimeout(timer);
      window.removeEventListener('paste', onPaste, true);
      place.remove();
      resolve(pasted);
    };
    const onPaste = (event: ClipboardEvent) => {
      event.preventDefault();
      event.stopPropagation();
      end(event.clipboardData ? readPaste(event.clipboardData) : undefined);
    };
    const timer = setTimeout(end, pasteEventMs);
    window.addEventListener('paste', onPaste, true);
  });
}

// The keys that copy and paste, for the remote keyboard: what they copy at
// the computer comes to this browser's clipboard, what they paste goes from
// it first, and on a computer that has Cmd for Ctrl, or the other way, they
// are pressed as that system knows them.
export function useClipboardKeys(
  mac: boolean,
  pressedKeys: MutableRefObject<Set<string>>,
  sendKeyEvent: (type: KeyType, code: string) => void
) {
  const { t } = useTranslation();
  const agent = useComputerAgent();
  const shared = useAtomValue(clipboardKeysAtom) && agent.exchange;
  const converted = useAtomValue(clipboardKeysConvertedAtom);
  const problem = useClipboardProblem();
  const now = useRef({ agent, shared, converted, problem, t });
  now.current = { agent, shared, converted, problem, t };

  useEffect(watchOwnClipboard, []);
  const closed = useRef(false);
  useEffect(() => {
    closed.current = false;
    return () => {
      closed.current = true;
    };
  }, []);

  // Counts what the person did: a paste that took long is not pressed into
  // the middle of something else.
  const inputs = useRef(0);
  useEffect(() => {
    const count = () => {
      inputs.current++;
    };
    document.addEventListener('pointerdown', count, true);
    return () => document.removeEventListener('pointerdown', count, true);
  }, []);

  return useMemo(() => {
    // Keys pressed while a paste is on its way, in their order.
    let held: { type: KeyType; code: string }[] | undefined;

    const convertedKeys = (action: ClipboardAction, code: string, keys: readonly string[]) => {
      const { agent, converted } = now.current;
      if (code === 'Insert' || !converted || !differentKeys(mac, agent.system)) return undefined;
      return computerModifiers(action, keys, agent.system === 'macos');
    };
    const tap = (code: string, modifiers: readonly string[]) => {
      for (const [type, key] of tapKeys(code, modifiers, pressedKeys.current))
        sendKeyEvent(type, key);
    };

    const copy = async () => {
      const { problem, t } = now.current;
      try {
        const result = await bringFromComputer(copyMs);
        if (result === 'truncated')
          message.warning(t('computer.truncated', { limit: t('computer.limitLong') }));
        // An empty clipboard and a program that went away are not worth a
        // word: the keys did what they do without it.
        else if (typeof result === 'object' && ['denied', 'failed'].includes(result.problem))
          problem(result.problem);
      } catch {
        problem('failed');
      }
    };

    const put = async ({ files, text, folders }: Pasted): Promise<PutResult | 'ownkeys'> => {
      const { agent, t } = now.current;
      if (folders) message.warning(t('computer.transfer.noFolders'));
      if (files.length > maxComputerFiles) {
        message.error(t('computer.transfer.tooMany', { count: maxComputerFiles }));
        return 'shown';
      }
      if (files.length > 0) return agent.files ? putFiles(files) : 'failed';
      if (folders) return 'shown';
      if (!text || !agent.paste) return 'ownkeys';
      // A long text goes as a file does.
      const bytes = clipboardBytes(text);
      if (!agent.files && bytes > maxClipboardBytes && bytes <= maxLongTextBytes) return 'failed';
      return putText(text);
    };

    const pasteFrom = async (code: string, modifiers: readonly string[], keys: Keys) => {
      const { problem, t } = now.current;
      const before = inputs.current;
      const mine: typeof held = [];
      held = mine;
      const waiting = () => held === mine;
      // Lets the held keys go, the paste first when it is ready.
      const release = (paste: boolean) => {
        if (!waiting()) return;
        held = undefined;
        if (paste) keys.down(code);
        for (const key of mine) {
          if (key.type === 'keyup') keys.up(key.code);
          else keys.down(key.code);
        }
      };

      const pasted = await pasteEvent();
      if (!waiting()) return;
      if (!pasted) return release(true);
      const long = pasted.files.length > 0 || clipboardBytes(pasted.text) > maxClipboardBytes;
      const result = put(pasted).catch(() => 'failed' as const);
      const timer = setTimeout(() => release(false), long ? 0 : holdMs);
      const done = await result;
      clearTimeout(timer);
      if (done !== 'ok' && done !== 'kept' && done !== 'ownkeys') {
        release(false);
        if (done !== 'shown') problem(done);
        return;
      }
      if (waiting()) return release(true);
      if (closed.current) return;
      if (inputs.current !== before || !document.hasFocus()) {
        // The card of the transfer says why nothing was sent.
        if (long && done === 'kept') return;
        const { agent, converted } = now.current;
        const cmd = converted ? mac : agent.system === 'macos';
        message.success(t('computer.pressPaste', { keys: cmd ? 'Cmd+V' : 'Ctrl+V' }));
        return;
      }
      if (long) dismissComputerTransfer();
      tap(code, modifiers);
    };

    return {
      // A paste key: true when it waits for the browser's clipboard, and the
      // event must keep its default.
      paste: (event: KeyboardEvent, code: string, keys: Keys) => {
        if (held || event.repeat || !now.current.shared) return false;
        const modifiers = [...pressedKeys.current].filter(isModifier);
        const action = clipboardAction(code, modifiers, mac);
        if (action !== 'paste') return false;
        void pasteFrom(code, convertedKeys(action, code, modifiers) ?? modifiers, keys);
        return true;
      },
      // A key that comes while a paste is on its way waits for it.
      hold: (type: KeyType, event: KeyboardEvent, code: string) => {
        if (type === 'keydown' && !event.repeat && !isModifier(code)) inputs.current++;
        if (!held) return false;
        if (!event.repeat) held.push({ type, code });
        return true;
      },
      // Presses a copy or paste key, and brings what it copies. False for
      // the keys that go the usual way, of which the copy keys are some.
      press: (code: string, repeat: boolean) => {
        const modifiers = [...pressedKeys.current].filter(isModifier);
        const { agent, shared, converted } = now.current;
        // Unconverted, the computer's own keys copy.
        const action =
          clipboardAction(code, modifiers, mac) ||
          (converted ? '' : clipboardAction(code, modifiers, agent.system === 'macos'));
        if (!action) return false;
        if (repeat) return true;
        const other = convertedKeys(action, code, modifiers);
        // A Mac does not tell the browser that a key was released while Cmd
        // is held.
        const tapped = other ?? (mac ? modifiers : undefined);
        if (tapped) tap(code, tapped);
        if (action !== 'paste' && shared) {
          // After the keys, which are sent at once.
          queueMicrotask(() => void copy());
        }
        return tapped !== undefined;
      },
      // The keys go somewhere else from now on. A paste that is still on its
      // way presses nothing, also when it holds no keys any more.
      reset: () => {
        inputs.current++;
        held = undefined;
      }
    };
  }, [mac, pressedKeys, sendKeyEvent]);
}
