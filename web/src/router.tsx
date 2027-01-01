import { createHashRouter } from 'react-router-dom';

import { ProtectedRoute } from '@/components/auth';
import { LazyRoot } from '@/components/lazy-root';
import { MainError } from '@/components/main-error';

export const router = createHashRouter([
  {
    // A page whose chunk did not load: an update of the device takes the old
    // ones away. The router would show its own page for developers.
    ErrorBoundary: MainError,
    children: [
      {
        path: '/auth/login',
        lazy: async () => {
          const { Login } = await import('./pages/auth/login');
          return { Component: Login };
        }
      },
      {
        path: '/auth/confirmed',
        lazy: async () => {
          const { Confirmed } = await import('./pages/auth/confirmed');
          return { Component: Confirmed };
        }
      },
      {
        path: '/',
        element: (
          <ProtectedRoute>
            <LazyRoot />
          </ProtectedRoute>
        ),
        children: [
          {
            // the overview or the remote screen, as the device is set
            path: '',
            lazy: async () => {
              const { Home } = await import('./pages/home');
              return { Component: Home };
            }
          },
          {
            // One page around its navigation: moving between the overview, the
            // settings, the remote screen and the assistant keeps it.
            lazy: async () => {
              const { Console } = await import('./pages/overview');
              return { Component: Console };
            },
            children: [
              { path: 'overview' },
              { path: 'status' },
              { path: 'settings/:tab?' },
              { path: 'screen' },
              // the drives and their images, an administrator's
              { path: 'media' },
              // the assistant's chat without the remote screen, an administrator's
              { path: 'agent' },
              // what the computer sent of its own log, an administrator's
              { path: 'computer-log' },
              // a shell of the device or a serial port, an administrator's
              { path: 'terminal/:kind?' }
            ]
          },
          {
            path: 'auth/linked',
            lazy: async () => {
              const { Linked } = await import('./pages/auth/linked');
              return { Component: Linked };
            }
          },
          {
            path: 'auth/password',
            lazy: async () => {
              const { Password } = await import('./pages/auth/password');
              return { Component: Password };
            }
          }
        ]
      },
      {
        // Without a session: the device was just found at this address.
        path: '/network/confirm',
        lazy: async () => {
          const { NetworkConfirm } = await import('./pages/network-confirm');
          return { Component: NetworkConfirm };
        }
      },
      {
        path: '/wifi',
        caseSensitive: false,
        lazy: async () => {
          const { Wifi } = await import('./pages/wifi');
          return { Component: Wifi };
        }
      }
    ]
  }
]);
