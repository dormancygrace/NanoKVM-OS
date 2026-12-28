import { ChangeEvent, useEffect, useRef, useState } from 'react';
import { Button, Checkbox, Divider, Input, Modal, Select } from 'antd';
import type { InputRef } from 'antd';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';
import { ClipboardIcon, ClipboardPasteIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { writeComputerClipboard } from '@/api/computer-agent.ts';
import { paste, type CodeInput } from '@/api/hid';
import { clipboardBytes, maxClipboardBytes, pasteKeys } from '@/lib/computer-agent.ts';
import { KeyboardReport } from '@/lib/keyboard.ts';
import * as storage from '@/lib/localstorage.ts';
import { client, MessageEvent } from '@/lib/websocket.ts';
import { hostOsAtom, keyboardLockAtom, type HostOs } from '@/jotai/keyboard.ts';
import { useComputerAgent } from '@/hooks/useComputerAgent.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

// The text area's limit when typing through the keyboard.
const maxTyped = 1024;

function press(keys: readonly string[]) {
  const keyboard = new KeyboardReport();
  const send = (report: Uint8Array) =>
    client.send(new Uint8Array([MessageEvent.Keyboard, ...report]));
  keys.forEach((key) => send(keyboard.keyDown(key)));
  send(keyboard.reset());
}

// The ways to type a character by its code that each system has.
const codeInputs: Record<HostOs, CodeInput[]> = {
  win: ['off', 'alt', 'alt-hex'],
  linux: ['off', 'linux'],
  mac: ['off', 'mac']
};

export const Paste = () => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);

  const [isModalOpen, setIsModalOpen] = useState(false);
  const [inputValue, setInputValue] = useState('');
  const [isClipboardSupported, setIsClipboardSupported] = useState(false);
  const [isReadingClipboard, setIsReadingClipboard] = useState(false);
  const [langue, setLangue] = useState(() => {
    const saved = storage.getPasteLayout();
    return ['en', 'en-GB', 'de', 'fr', 'ru', 'es', 'it', 'ja'].includes(saved) ? saved : 'en';
  });
  const [speed, setSpeed] = useState(storage.getPasteSpeed);
  const hostOs = useAtomValue(hostOsAtom);
  const [savedCodeInput, setSavedCodeInput] = useState(storage.getPasteCodeInput);
  // The saved choice may be another system's.
  const codeInput = codeInputs[hostOs].find((value) => value === savedCodeInput) ?? 'off';
  const [errMsg, setErrMsg] = useState('');
  const [isLoading, setIsLoading] = useState(false);

  // Through the computer's clipboard, where its program is connected: any
  // text at once, whatever the keyboard layout. Typing stays for what the
  // program does not reach, such as a sign-in screen.
  const agent = useComputerAgent();
  const [typing, setTyping] = useState(false);
  const shortcut = typing ? '' : agent.paste;
  const tooLongToType = !shortcut && inputValue.length > maxTyped;
  const invalid = tooLongToType || (!shortcut && !canType(inputValue, langue, codeInput));

  const inputRef = useRef<InputRef>(null);

  const languages = [
    { value: 'en', label: t('keyboard.dropdownEnglish') },
    { value: 'en-GB', label: t('keyboard.dropdownEnglishUK') },
    { value: 'de', label: t('keyboard.dropdownGerman') },
    { value: 'fr', label: t('keyboard.dropdownFrench') },
    { value: 'ru', label: t('keyboard.dropdownRussian') },
    { value: 'es', label: t('keyboard.dropdownSpanish') },
    { value: 'it', label: t('keyboard.dropdownItalian') },
    { value: 'ja', label: t('keyboard.dropdownJapanese') }
  ];

  useEffect(() => {
    setIsClipboardSupported('clipboard' in navigator);
  }, []);

  // The toolbar can drop this menu with the dialog open: no close event comes then.
  useEffect(
    () => () => setKeyboardLock({ source: 'paste-modal', locked: false }),
    [setKeyboardLock]
  );

  function onChange(e: ChangeEvent<HTMLTextAreaElement>) {
    setInputValue(e.target.value);
  }

  async function readFromClipboard() {
    if (isReadingClipboard) return;
    setIsReadingClipboard(true);

    try {
      const text = await navigator.clipboard.readText();
      if (!text) {
        return;
      }
      setInputValue((value) => value + text);
    } catch (error) {
      if (error instanceof Error && error.name === 'NotAllowedError') {
        setErrMsg(t('keyboard.clipboardPermissionDenied'));
        return;
      }
      setErrMsg(t('keyboard.clipboardReadError'));
    } finally {
      setIsReadingClipboard(false);
    }
  }

  function submit() {
    if (isLoading || !inputValue || tooLongToType) return;
    if (shortcut && clipboardBytes(inputValue) > maxClipboardBytes) {
      setErrMsg(t('computer.clipboardErrors.toolong', { limit: t('computer.limitShort') }));
      return;
    }
    setIsLoading(true);

    (shortcut ? writeComputerClipboard(inputValue) : paste(inputValue, langue, speed, codeInput))
      .then((rsp) => {
        if (rsp.code !== 0) {
          setErrMsg(shortcut ? t('computer.pasteFailed') : rsp.msg);
          return;
        }
        if (shortcut) press(pasteKeys[shortcut]);

        setInputValue('');
        setErrMsg('');
        setIsModalOpen(false);
      })
      .catch(() => setErrMsg(t('error.requestFailed')))
      .finally(() => {
        setIsLoading(false);
      });
  }

  function afterOpenChange(open: boolean) {
    if (open) {
      inputRef.current?.focus();
    }

    setKeyboardLock({ source: 'paste-modal', locked: open });
  }

  // With an input by code the server names what cannot be typed.
  function canType(value: string, selectedLangue: string, selectedCodeInput: CodeInput) {
    return selectedCodeInput !== 'off' || isValidForLanguage(value, selectedLangue);
  }

  function isValidForLanguage(value: string, selectedLangue: string) {
    const isRussian = selectedLangue === 'ru';
    const isFrench = selectedLangue === 'fr';
    const isSpanish = selectedLangue === 'es';
    const isGerman = selectedLangue === 'de';
    const isItalian = selectedLangue === 'it';
    const isUK = selectedLangue === 'en-GB';

    for (const ch of value) {
      const code = ch.codePointAt(0) ?? 0;

      if (isRussian) {
        // Cyrillic letters, digits and the punctuation of the Russian layout: no Latin letters. The server names
        // any character the layout has no key for.
        if (
          (code >= 0x0410 && code <= 0x044f) ||
          code === 0x0401 ||
          code === 0x0451 ||
          code === 0x2116 ||
          ch === '\n' ||
          ch === '\t' ||
          /[0-9 !"%:?*()_=+\\/.,;-]/.test(ch)
        ) {
          continue;
        }
        return false;
      } else if (isUK) {
        if (code <= 0x7f || ch === '£' || ch === '¬' || ch === '€') continue;
        return false;
      } else if (isFrench || isSpanish || isGerman || isItalian) {
        // ASCII, Latin-1/Extended accented characters (ä ö ü ß é è à ò ù ñ ¡ ¿ ° £ § etc.) and € (U+20AC).
        // The server names any character the layout has no key for.
        if (code <= 0x7f) continue;
        if (code >= 0x00a0 && code <= 0x017e) continue;
        if (code === 0x20ac) continue;
        return false;
      } else {
        // For English and Japanese, only allow ASCII
        if (code <= 0x7f) continue;
        return false;
      }
    }
    return true;
  }

  return (
    <>
      <MenuRow icon={<ClipboardIcon size={18} />} onClick={() => setIsModalOpen(true)}>
        {t('keyboard.paste')}
      </MenuRow>

      <Modal
        open={isModalOpen}
        centered={false}
        footer={null}
        onCancel={() => setIsModalOpen(false)}
        afterOpenChange={afterOpenChange}
      >
        <div className="flex flex-col">
          <span className="text-xl">{t('keyboard.paste')}</span>
          {(shortcut || codeInput === 'off') && (
            <span className="text-fg-muted text-sm">
              {t(shortcut ? 'computer.pasteTips' : 'keyboard.tips', {
                limit: t('computer.limitShort')
              })}
            </span>
          )}
        </div>

        <Divider style={{ margin: '14px 0' }} />

        <div
          className={clsx(
            'flex w-full flex-wrap items-center gap-3 pb-2',
            isClipboardSupported ? 'justify-start' : 'justify-end'
          )}
        >
          {isClipboardSupported && (
            <Button
              color="default"
              variant="filled"
              icon={<ClipboardPasteIcon size={16} />}
              loading={isReadingClipboard}
              onClick={readFromClipboard}
              className="flex items-center"
            >
              {t('keyboard.readClipboard')}
            </Button>
          )}

          {agent.paste && (
            <Checkbox
              checked={typing}
              onChange={(event) => {
                setTyping(event.target.checked);
                setErrMsg('');
              }}
            >
              {t('computer.pasteTyping')}
            </Checkbox>
          )}

          {!shortcut && (
            <>
              <Select
                aria-label={t('keyboard.pasteLayout')}
                value={langue}
                variant="filled"
                onChange={(value) => {
                  setLangue(value);
                  storage.setPasteLayout(value);
                }}
                options={languages}
              ></Select>
              <Select
                aria-label={t('keyboard.pasteSpeed')}
                value={speed}
                variant="filled"
                popupMatchSelectWidth={false}
                onChange={(value) => {
                  setSpeed(value);
                  storage.setPasteSpeed(value);
                }}
                options={[
                  { value: 'normal', label: t('keyboard.pasteSpeedNormal') },
                  { value: 'slow', label: t('keyboard.pasteSpeedSlow') }
                ]}
              ></Select>
            </>
          )}
        </div>

        {!shortcut && (
          <div className="pb-3">
            <div className="flex flex-wrap items-center gap-x-3 gap-y-1">
              <label htmlFor="paste-code-input" className="text-sm">
                {t('keyboard.codeInput.label')}
              </label>
              <Select
                id="paste-code-input"
                value={codeInput}
                variant="filled"
                popupMatchSelectWidth={false}
                onChange={(value) => {
                  setSavedCodeInput(value);
                  storage.setPasteCodeInput(value);
                }}
                options={codeInputs[hostOs].map((value) => ({
                  value,
                  label: t(`keyboard.codeInput.${value}.label`)
                }))}
              />
            </div>
            {codeInput !== 'off' && (
              <div className="text-fg-muted pt-1 text-xs">
                {t(`keyboard.codeInput.${codeInput}.hint`)}
              </div>
            )}
          </div>
        )}

        <Input.TextArea
          ref={inputRef}
          value={inputValue}
          status={invalid ? 'error' : ''}
          showCount
          maxLength={shortcut ? maxClipboardBytes : maxTyped}
          autoSize={{ minRows: 6, maxRows: 12 }}
          placeholder={t('keyboard.placeholder')}
          onFocus={() => setErrMsg('')}
          onChange={onChange}
        />

        {errMsg && <div className="text-danger pt-1 text-sm">{errMsg}</div>}

        <div className="flex justify-center py-5">
          <Button
            type="primary"
            loading={isLoading}
            disabled={tooLongToType}
            htmlType="submit"
            style={{ width: '300px', maxWidth: '100%' }}
            onClick={submit}
          >
            {t('keyboard.submit')}
          </Button>
        </div>
      </Modal>
    </>
  );
};
