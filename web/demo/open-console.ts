import { useNavigate } from 'react-router-dom';

// Every window of the demo is a device of its own, signed out: the console
// opens here, on the simulated host this page shows.
export function useOpenConsole() {
  const navigate = useNavigate();
  return () => void navigate('/screen');
}

export const useConsoleLink = () => undefined;
