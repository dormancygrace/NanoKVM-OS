import { ChangeEvent, useEffect, useRef, useState } from 'react';
import { Button, Divider, Input, Modal, Select } from 'antd';
import type { InputRef } from 'antd';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';
import { ClipboardIcon, ClipboardPasteIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { paste, type CodeInput } from '@/api/hid';
import * as storage from '@/lib/localstorage.ts';
import { hostOsAtom, keyboardLockAtom, type HostOs } from '@/jotai/keyboard.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

type InputStatus = '' | 'error';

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
  const [status, setStatus] = useState<InputStatus>('');
  const [errMsg, setErrMsg] = useState('');
  const [isLoading, setIsLoading] = useState(false);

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

  function onChange(e: ChangeEvent<HTMLTextAreaElement>) {
    const value = e.target.value;
    setStatus(canType(value, langue, codeInput) ? '' : 'error');
    setInputValue(value);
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
    if (isLoading || !inputValue) return;
    setIsLoading(true);

    paste(inputValue, langue, speed, codeInput)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setErrMsg(rsp.msg);
          return;
        }

        setInputValue('');
        setStatus('');
        setErrMsg('');
        setIsModalOpen(false);
      })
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
          {codeInput === 'off' && (
            <span className="text-fg-muted text-sm">{t('keyboard.tips')}</span>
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

          <Select
            aria-label={t('keyboard.pasteLayout')}
            value={langue}
            variant="filled"
            onChange={(value) => {
              setLangue(value);
              storage.setPasteLayout(value);
              setStatus(canType(inputValue, value, codeInput) ? '' : 'error');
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
        </div>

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
                setStatus(canType(inputValue, langue, value) ? '' : 'error');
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

        <Input.TextArea
          ref={inputRef}
          value={inputValue}
          status={status}
          showCount
          maxLength={1024}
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
