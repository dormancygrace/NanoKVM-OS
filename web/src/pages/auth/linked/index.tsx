import { useAuth } from '@/contexts/auth.ts';
import { Navigate, useSearchParams } from 'react-router-dom';

/*
 * Where the provider leads back to when an account of the device is linked to
 * a person there: the account's settings, which ask whether it is the right
 * one, or say why it did not work (?sso=).
 */
export const Linked = () => {
  const { account } = useAuth();
  const [params] = useSearchParams();
  const problem = params.get('sso');
  const page = account.role === 'admin' ? 'system-users' : 'account';
  const search = new URLSearchParams(problem ? { sso: problem } : { link: '1' });
  return <Navigate to={`/settings/${page}?${search}`} replace />;
};
