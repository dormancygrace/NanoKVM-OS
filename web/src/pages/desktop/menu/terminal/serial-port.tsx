import { useState } from 'react';
import { Button, InputNumber, Modal, Radio, RadioChangeEvent, Select } from 'antd';
import { useSetAtom } from 'jotai';
import { SquareTerminalIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { MenuRow } from '@/components/ui/menu.tsx';
import { openSerialTerminal } from '@/pages/terminal/launch.ts';

// The parameters of a serial port. onSubmit gets them as a query.
export const SerialForm = ({ onSubmit }: { onSubmit: (query: string) => void }) => {
  const { t } = useTranslation();
  const [port, setPort] = useState('/dev/ttyS1');
  const [baudrate, setBaudrate] = useState(115200);
  const [parity, setParity] = useState<string>('none');
  const [flowControl, setFlowControl] = useState<string>('none');
  const [dataBits, setDataBits] = useState(8);
  const [stopBits, setStopBits] = useState(1);

  function handleRadioChange(e: RadioChangeEvent) {
    setPort(e.target.value);
  }

  function onInputNumberChange(value: number | null) {
    if (value === null) return;
    setBaudrate(value);
  }

  function submit() {
    onSubmit(
      new URLSearchParams({
        port,
        baud: String(baudrate),
        parity,
        flowControl,
        dataBits: String(dataBits),
        stopBits: String(stopBits)
      }).toString()
    );
  }

  return (
    <>
      <div className="flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.serialPort')}</div>
        <Radio.Group
          aria-label={t('terminal.serialPort')}
          size="large"
          value={port}
          onChange={handleRadioChange}
        >
          <Radio value="/dev/ttyS1">
            <code>/dev/ttyS1</code>
          </Radio>
          <Radio value="/dev/ttyS2">
            <code>/dev/ttyS2</code>
          </Radio>
        </Radio.Group>
      </div>

      <div className="mt-7 flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.baudrate')}</div>
        <InputNumber
          controls={false}
          min={1}
          defaultValue={115200}
          onChange={onInputNumberChange}
        />
      </div>

      <div className="mt-7 flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.parity')}</div>
        <div className="w-1/2">
          <Select
            defaultValue="none"
            value={parity}
            onChange={setParity}
            options={[
              { label: t('terminal.parityNone'), value: 'none' },
              { label: t('terminal.parityEven'), value: 'even' },
              { label: t('terminal.parityOdd'), value: 'odd' }
            ]}
          />
        </div>
      </div>

      <div className="mt-7 flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.flowControl')}</div>
        <div className="w-1/2">
          <Select
            defaultValue="none"
            value={flowControl}
            onChange={setFlowControl}
            options={[
              { label: t('terminal.flowControlNone'), value: 'none' },
              { label: t('terminal.flowControlSoft'), value: 'soft' },
              { label: t('terminal.flowControlHard'), value: 'hard' }
            ]}
          />
        </div>
      </div>

      <div className="mt-7 flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.dataBits')}</div>
        <div className="w-1/2">
          <Select
            defaultValue={8}
            value={dataBits}
            onChange={setDataBits}
            options={[
              { label: '5', value: 5 },
              { label: '6', value: 6 },
              { label: '7', value: 7 },
              { label: '8', value: 8 }
            ]}
          />
        </div>
      </div>

      <div className="mt-7 flex items-center space-x-[20px]">
        <div className="text-fg-muted flex w-[80px] justify-end">{t('terminal.stopBits')}</div>
        <div className="w-1/2">
          <Select
            defaultValue={1}
            value={stopBits}
            onChange={setStopBits}
            options={[
              { label: '1', value: 1 },
              { label: '2', value: 2 }
            ]}
          />
        </div>
      </div>

      <div className="mt-10 mb-3 flex justify-center">
        <Button type="primary" onClick={submit}>
          {t('terminal.confirm')}
        </Button>
      </div>
    </>
  );
};

export const SerialPort = () => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const [isModalOpen, setIsModalOpen] = useState(false);

  function openModal() {
    setKeyboardLock({ source: 'serial-port-modal', locked: true });
    setIsModalOpen(true);
  }

  function closeModal() {
    setKeyboardLock({ source: 'serial-port-modal', locked: false });
    setIsModalOpen(false);
  }

  return (
    <>
      <MenuRow icon={<SquareTerminalIcon size={16} />} onClick={openModal}>
        {t('terminal.serial')}
      </MenuRow>

      <Modal open={isModalOpen} title={t('terminal.serial')} footer={null} onCancel={closeModal}>
        <div className="mt-10">
          <SerialForm
            onSubmit={(query) => {
              closeModal();
              openSerialTerminal(query);
            }}
          />
        </div>
      </Modal>
    </>
  );
};
