import type { UserRole } from '@/api/auth.ts';
import { http } from '@/lib/http';

// The groups that give each role, and the role of everyone else ('': none).
export type ExternalRoles = {
  admin: string[];
  user: string[];
  viewer: string[];
  otherwise: '' | 'user' | 'viewer';
};

export type LdapSettings = {
  enabled: boolean;
  server: string;
  port: number;
  security: 'ldaps' | 'starttls' | 'none';
  ca: string;
  skipVerify: boolean;
  bindDn: string;
  bindPasswordSet: boolean;
  // Only sent, and only when it changes.
  bindPassword?: string;
  baseDn: string;
  userFilter: string;
  groupAttribute: string;
  groupBase: string;
  groupFilter: string;
  roles: ExternalRoles;
};

export type OidcSettings = {
  enabled: boolean;
  name: string;
  issuer: string;
  clientId: string;
  clientSecretSet: boolean;
  clientSecret?: string;
  ca: string;
  scopes: string;
  usernameClaim: string;
  groupsClaim: string;
  roles: ExternalRoles;
};

export type ExternalSignIn = {
  ldap: LdapSettings;
  oidc: OidcSettings;
  // To register at the provider, for the address this page is open at.
  redirectUri: string;
};

export type LdapTest = {
  result: 'ok' | 'wrong' | 'failed';
  detail: string;
  dn: string;
  role: '' | UserRole;
  groups: string[];
};

// The start of a sign-in at the provider: the browser goes there.
export const oidcStartPath = '/api/auth/oidc/start';

// Without a session: the name on the sign-in page's button, if there is one.
export function getSignInMethods() {
  return http.get<{ oidc?: string }>('/api/auth/methods');
}

export function getExternalSignIn() {
  return http.get<ExternalSignIn>('/api/auth/external');
}

export function setLdap(settings: LdapSettings) {
  return http.post<ExternalSignIn>('/api/auth/external/ldap', settings, { sensitive: true });
}

export function setOidc(settings: OidcSettings) {
  return http.post<ExternalSignIn>('/api/auth/external/oidc', settings, { sensitive: true });
}

export function testLdap(username: string, password: string, settings: LdapSettings) {
  return http.post<LdapTest>(
    '/api/auth/external/ldap/test',
    { username, password, settings },
    { sensitive: true }
  );
}

export function testOidc(settings: OidcSettings) {
  return http.post<null>('/api/auth/external/oidc/test', settings, { sensitive: true });
}
