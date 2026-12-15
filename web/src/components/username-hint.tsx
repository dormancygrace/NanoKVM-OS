// The account a password form sets the password of, for password managers. Without a
// username field in the form they take the first password field for one. Hidden and
// not focusable; the form does not submit it.
export const UsernameHint = ({ username }: { username: string }) => (
  <input
    type="text"
    name="username"
    autoComplete="username"
    value={username}
    readOnly
    hidden
    tabIndex={-1}
    aria-hidden="true"
  />
);
