import { http } from '@/lib/http';

// admin changes the device, user also operates the host, viewer only watches.
export type UserRole = 'admin' | 'user' | 'viewer';

// A role from the server; anything unknown is treated as the most limited one.
export function parseRole(role: unknown): UserRole {
  return role === 'admin' || role === 'user' ? role : 'viewer';
}

export type AccountOrigin = 'ldap' | 'oidc';

export type Account = {
  username: string;
  role: UserRole;
  // The server only answers password-change routes until this is cleared.
  mustChangePassword?: boolean;
  // Two-factor authentication; absent on older servers.
  totpEnabled?: boolean;
  recoveryCodesLeft?: number;
  // Where the account signs in when it is not one of the device.
  origin?: AccountOrigin;
};

export type User = Omit<Account, 'mustChangePassword' | 'recoveryCodesLeft'> & {
  enabled: boolean;
  systemAccount?: boolean;
  // The name at the OpenID Connect provider an account of the device is
  // linked to.
  oidcLink?: string;
};

// The login answer of an account with two-factor authentication: finish it
// with loginTOTP within five minutes.
export const LOGIN_TOTP_REQUIRED = -6;
// The device clock is not set, so codes cannot be checked (recovery codes can).
export const TOTP_CLOCK_NOT_SET = -7;
// The challenge expired, ran out of attempts or the account changed.
export const LOGIN_EXPIRED = -8;

// The LDAP directory did not answer, or its account has no role here.
export const LOGIN_DIRECTORY_DOWN = -12;
export const LOGIN_NO_ACCESS = -13;

export function login(username: string, password: string) {
  const data = {
    username,
    passwordEncoding: 'plain',
    password
  };
  return http.post<{ token: string } | { challenge: string } | null>('/api/auth/login', data, {
    sensitive: true
  });
}

export function loginTOTP(challenge: string, otp: string) {
  return http.post<null>('/api/auth/login/totp', { challenge, otp }, { sensitive: true });
}

export function totpSetup() {
  return http.post<{ secret: string; uri: string }>('/api/auth/totp/setup', null, {
    sensitive: true
  });
}

export function totpEnable(otp: string) {
  return http.post<{ recoveryCodes: string[] }>(
    '/api/auth/totp/enable',
    { otp },
    { sensitive: true }
  );
}

export function totpDisable(password: string, otp: string) {
  return http.post<null>(
    '/api/auth/totp/disable',
    { password, otp, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}

export function totpRecoveryCodes(password: string, otp: string) {
  return http.post<{ recoveryCodes: string[] }>(
    '/api/auth/totp/recovery-codes',
    { password, otp, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}

export function resetUserTOTP(username: string) {
  return http.delete<null>(`/api/auth/users/${encodeURIComponent(username)}/totp`);
}

export function logout() {
  return http.post<null>('/api/auth/logout');
}

// Sign-out after inactivity, in seconds: the limit (0 is none), what is left
// of this sign-in's period, and the limits that can be set.
export type IdleState = { available: boolean; limit: number; left: number; limits: number[] };

export function getIdle() {
  return http.get<IdleState>('/api/auth/idle');
}

// Input was seen in the page: the period starts again.
export function reportActivity() {
  return http.post<IdleState>('/api/auth/activity');
}

export function setIdle(limit: number) {
  return http.post<IdleState>('/api/auth/idle', { limit });
}

// A sign-in to the web interface: times in seconds, connections are its open
// streams and sockets.
export type SignIn = {
  id: string;
  username: string;
  address: string;
  userAgent: string;
  signedIn: number;
  seen: number;
  expires: number;
  connections: number;
  current: boolean;
};

// The account's own sign-ins, or everyone's for an administrator.
export function getSignIns() {
  return http.get<{ signIns: SignIn[] }>('/api/auth/sign-ins');
}

export function endSignIn(id: string) {
  return http.delete<null>(`/api/auth/sign-ins/${encodeURIComponent(id)}`);
}

// Every sign-in of this account but the one that asks.
export function endOtherSignIns() {
  return http.post<null>('/api/auth/sign-ins/end-others');
}

// A token of a program: times in seconds, expires 0 is never, used 0 not yet.
export type ApiToken = {
  id: string;
  name: string;
  username: string;
  role: UserRole;
  created: number;
  expires: number;
  used: number;
  address: string;
};

export function getApiTokens() {
  return http.get<{ tokens: ApiToken[] }>('/api/auth/tokens');
}

// The answer has the token's text, which the server does not keep.
export function createApiToken(name: string, role: UserRole, days: number) {
  return http.post<{ token: string }>('/api/auth/tokens', { name, role, days });
}

export function deleteApiToken(id: string) {
  return http.delete<null>(`/api/auth/tokens/${encodeURIComponent(id)}`);
}

export function getAccount() {
  return http.get<Account>('/api/auth/account');
}

// A forced change of the factory password sends no current password and
// returns signedIn: the browser has a new session.
export function changePassword(currentPassword: string, password: string) {
  return http.post<{ signedIn?: boolean } | null>(
    '/api/auth/password',
    { currentPassword, password, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}

export function getUsers() {
  return http.get<{ users: User[] }>('/api/auth/users');
}

export function createUser(username: string, password: string, role: UserRole) {
  return http.post<null>(
    '/api/auth/users',
    { username, password, role, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}

export function updateUser(
  username: string,
  data: Partial<Pick<User, 'username' | 'role' | 'enabled'>>
) {
  return http.request<null>({
    method: 'put',
    url: `/api/auth/users/${encodeURIComponent(username)}`,
    data
  });
}

export function deleteUser(username: string) {
  return http.delete<null>(`/api/auth/users/${encodeURIComponent(username)}`);
}

export function resetUserPassword(username: string, password: string) {
  return http.post<null>(
    `/api/auth/users/${encodeURIComponent(username)}/password`,
    { password, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}

// The confirmation that routes acting as root ask for (lib/recheck.ts).
export function getRecheck() {
  return http.get<{ fresh: boolean; totp: boolean; oidc?: boolean }>('/api/auth/recheck');
}

export function recheck(password: string, otp: string) {
  return http.post<null>(
    '/api/auth/recheck',
    { password, otp, passwordEncoding: 'plain' },
    { sensitive: true }
  );
}
