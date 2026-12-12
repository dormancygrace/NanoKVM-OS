import { Modal } from 'antd';
import { useTranslation } from 'react-i18next';
import type { Blocker } from 'react-router-dom';

// Asks before a move inside the interface (a link of the navigation, Back)
// takes away the page that serves an image from this computer: the computer
// would lose the disc it may be installing from. blocker: the move that is
// held for this question (a router has one blocker, pages/overview holds it).
export const BrowserImageGuard = ({ blocker }: { blocker?: Blocker }) => {
  const { t } = useTranslation();

  return (
    <Modal
      centered
      open={blocker?.state === 'blocked'}
      title={t('image.remote.leaveTitle')}
      okText={t('image.remote.leaveOk')}
      okButtonProps={{ danger: true }}
      cancelText={t('image.remote.leaveCancel')}
      onOk={() => blocker?.proceed?.()}
      onCancel={() => blocker?.reset?.()}
    >
      <p className="text-fg-muted text-sm">{t('image.remote.leaveContent')}</p>
    </Modal>
  );
};
