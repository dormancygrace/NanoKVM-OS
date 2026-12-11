import clsx from 'clsx';
import { LoaderCircleIcon, type LucideProps } from 'lucide-react';

// The one sign of "working on it" beside a label or in place of an icon.
// For a whole area that loads, use antd's <Spin />.
export const Spinner = ({ size = 16, className, ...props }: LucideProps) => (
  <LoaderCircleIcon
    size={size}
    className={clsx('animate-spin', className)}
    aria-hidden
    {...props}
  />
);
