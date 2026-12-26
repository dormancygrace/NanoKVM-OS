# Import SSH public keys

An administrator can import public keys before turning on SSH. Open
**Settings → System → Security → SSH public keys**. Only the SSH banner
setting is hidden while SSH is off.

Choose a public key file or paste OpenSSH public keys, one per line. Select
**Import keys** and confirm with the current web administrator password. Wrong
ones count toward the lockout of the sign-in page.
The result shows how many keys were added or skipped and the SHA256 fingerprints
of newly added keys. Files are read locally and shown in the text area before
submission. The maximum input is 32 KiB / 100 non-comment key lines.

Keys grant SSH access as Linux **root**. Importing keys leaves the SSH service
and its authentication settings unchanged.

Supported public keys: Ed25519, RSA (at least 2048 bits), ECDSA P-256/P-384/P-521,
and OpenSSH FIDO security keys. Do not upload a private key. Certificates and
`authorized_keys` options are not accepted through this importer. Any malformed
line rejects the entire import. Blank lines and comments are allowed.

Existing `/root/.ssh/authorized_keys` contents, comments and restrictions are
preserved. Duplicate public-key material is skipped even when comments differ
or the existing key has restrictions; importing cannot remove those restrictions.
New entries are appended with an atomic replacement, directory mode 0700 and file
mode 0600. Imports are serialized and symlink/non-regular targets are refused.
The GUI does not remove keys or replace the existing list.

[Settings backup and reset](SETTINGS-RECOVERY.md) includes this same authorized-keys
file in its users category: **Keep users** retains it, independently of **Keep apps**.

Imports are logged with the administrator, connection address and added key
fingerprints. Passwords and full public-key text are not logged.
