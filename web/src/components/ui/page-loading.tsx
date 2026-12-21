import { Spin } from 'antd';
import clsx from 'clsx';

export const PageLoading = ({ className = 'pt-10' }: { className?: string }) => (
  <div className={clsx('flex items-center justify-center', className)}>
    <Spin />
  </div>
);
