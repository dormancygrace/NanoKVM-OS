import { useState } from 'react';
import { Button } from 'antd';
import { CheckIcon, PlusIcon, SearchIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { addWolMac, scanWol, type LanHost } from '@/api/network.ts';
import { requestErrorText } from '@/lib/request-error.ts';

type LanScanProps = {
  networkInterface: string;
  // the addresses already in the list below
  listed: string[];
  onAdded: () => void;
};

// Finds the computers that are on now, to add them to the list and wake them
// later: one that is off does not answer.
export const LanScan = ({ networkInterface, listed, onAdded }: LanScanProps) => {
  const { t } = useTranslation();
  const [isScanning, setIsScanning] = useState(false);
  const [network, setNetwork] = useState('');
  const [hosts, setHosts] = useState<LanHost[]>([]);
  const [error, setError] = useState('');

  function showError(failure: unknown) {
    setError(requestErrorText(failure, t('wol.scan.failed')) ?? '');
  }

  async function scan() {
    setIsScanning(true);
    setError('');
    setNetwork('');
    setHosts([]);
    try {
      const rsp = await scanWol(networkInterface);
      if (rsp.code !== 0) {
        showError(rsp);
        return;
      }
      setNetwork(rsp.data.network);
      setHosts(rsp.data.hosts);
    } catch (err) {
      showError(err);
    } finally {
      setIsScanning(false);
    }
  }

  async function add(host: LanHost) {
    setError('');
    try {
      const rsp = await addWolMac(host.mac, host.name);
      if (rsp.code !== 0) showError(rsp);
      else onAdded();
    } catch (err) {
      showError(err);
    }
  }

  return (
    <div className="space-y-2 pb-3">
      <Button
        block
        icon={<SearchIcon size={16} />}
        loading={isScanning}
        disabled={!networkInterface}
        onClick={scan}
      >
        {t(isScanning ? 'wol.scan.running' : 'wol.scan.start')}
      </Button>
      {error && <div className="text-danger text-sm wrap-break-word">{error}</div>}
      {network && (
        <div className="text-fg-muted text-xs">
          {t(hosts.length > 0 ? 'wol.scan.found' : 'wol.scan.none', { network })}
        </div>
      )}
      {hosts.length > 0 && (
        <ul className="divide-line border-line rounded-panel m-0 max-h-60 list-none divide-y overflow-y-auto border p-0">
          {hosts.map((host) => {
            const isListed = listed.some((mac) => mac.toUpperCase() === host.mac);
            const label = host.name || host.addresses[0];
            return (
              <li key={host.mac} className="flex items-center gap-2 px-3 py-1.5">
                <div className="min-w-0 flex-1">
                  <div className="truncate text-sm">{label}</div>
                  <div className="text-fg-muted truncate font-mono text-xs">
                    {[host.name && host.addresses[0], host.mac].filter(Boolean).join(' · ')}
                  </div>
                </div>
                {isListed ? (
                  <CheckIcon
                    size={16}
                    className="text-success mr-2"
                    aria-label={t('wol.scan.listed')}
                  />
                ) : (
                  <Button
                    type="text"
                    aria-label={t('wol.scan.add', { name: label })}
                    title={t('wol.scan.add', { name: label })}
                    className="hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                    onClick={() => add(host)}
                  >
                    <PlusIcon size={16} />
                  </Button>
                )}
              </li>
            );
          })}
        </ul>
      )}
    </div>
  );
};
