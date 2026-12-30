// Why a sign-in at the OpenID Connect provider failed: the server leads the
// browser back with one of these words, each a text of auth.external.
const problems = [
  'off',
  'busy',
  'provider',
  'expired',
  'cancelled',
  'clock',
  'name',
  'role',
  'taken',
  'used',
  'disabled',
  'person',
  'again'
];

export function signInProblem(word: string) {
  return problems.includes(word) ? `auth.external.${word}` : 'auth.error';
}
