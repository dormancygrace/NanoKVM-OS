# Sign-in through LDAP and OpenID Connect

People can sign in with an account they already have: with their password in an LDAP directory
(OpenLDAP, Active Directory, FreeIPA, lldap), or at an OpenID Connect provider (Keycloak, Authentik,
Authelia, Dex, Microsoft Entra ID, Google). Both are set in **Settings → System → Users and security →
LDAP, OpenID Connect** and are off at first.

The device's own [accounts](ACCOUNTS.md) keep working. They are asked first and need neither the
directory nor the provider, so an administrator can sign in while those are down. Keep the device
owner's password for that.

## Accounts and roles

A person gets an account on the device at the first sign-in. It is in the list of users with its
origin; its name, password and role are not changed there.

- **The role** comes from the person's groups, and is read again at each sign-in. The highest role that
  one of the groups gives counts. **Everyone else** can be let in as a user or a viewer; without that,
  a person in none of the groups is refused. When the role has changed, or there is none any more, the
  person's older sessions end at that sign-in.
- **To keep someone out**, disable the account. A deleted one is made again at the next sign-in.
- **A session lasts** as long as one of a device's account. The device does not ask the directory or
  the provider in between: after someone has left, disable or delete the account to end the sessions.
  The same goes for the person's [API tokens](API.md); they are deleted when a sign-in finds that no
  group gives a role any more.
- **Names** are in lower case. Of an e-mail address the part before `@` is taken, and characters an
  account name cannot have become `_`. A name that an account of the device or another person already
  has is refused, never taken over.
- **Switching LDAP or OpenID Connect off** ends the sessions of its accounts and deletes their API tokens.

## LDAP

The device finds the person with the filter, reads the groups and checks the password by signing in to
the directory with it. **Check** does the same with the settings on the page, before they are saved, and
shows the entry, its groups and the role.

| Setting | OpenLDAP, FreeIPA, lldap | Active Directory |
| --- | --- | --- |
| Encryption | LDAPS (636), StartTLS (389) or none (389) | the same; many domains refuse a password sent without encryption |
| Account for the search | `cn=nanokvm,ou=services,dc=example,dc=com` with its password | `{username}@corp.example.com`, no password |
| Filter for the person | `(uid={username})` | `(&(objectClass=user)(sAMAccountName={username}))` |
| Attribute with the groups | `memberOf` | `memberOf` |

With `{username}` in the account for the search, the person's own name and password are used for it. The
entry that the filter finds must then take the same password.
Where a directory has no `memberOf`, a filter finds the groups: `(member={dn})`, or `(memberUid={username})`
for POSIX groups. In Active Directory `(member:1.2.840.113556.1.4.1941:={dn})` also finds the groups a
group is in.

A group is written by its name or its whole DN. Write the DN when the directory has the name in more
than one place, or lets people make groups themselves.

The certificate is checked against the public authorities, or against the one given on the page: that of
your own authority or of the server.

**LDAP without encryption** works too, for a directory that offers neither. The page warns that names and
passwords then cross the network readable; use it only where nobody else can listen. A StartTLS that the
directory refuses is an error and never falls back to it.

Wrong passwords count toward the device's own lockout. When the directory does not answer within ten
seconds, the sign-in page says so and nothing is counted. The device's log names the reason of every
refusal.

An account from LDAP can add the device's [second factor](TWO-FACTOR.md).

## OpenID Connect

1. At the provider, make a client for a web application with the authorization code flow. Register the
   **redirect address** the page shows. It is for the address the page is open at
   (`https://<address>/api/auth/oidc/callback`): people must open the device at the same one, so use its
   name rather than an address that changes. Most providers take only HTTPS.
2. Enter the provider's address, the client ID and, unless the client is a public one, its secret.
3. Name the groups for the roles, and save. The sign-in page then has the provider's button.

| Provider | Address | Groups |
| --- | --- | --- |
| Keycloak | `https://sso.example.com/realms/<realm>` | a *Group Membership* mapper named `groups`, or realm roles: claim `realm_access.roles` with *Add to ID token* or *Add to userinfo* on |
| Authentik | `https://sso.example.com/application/o/<application>/` | `groups`, in the scope `profile` |
| Authelia | `https://auth.example.com` | add the scope `groups` |
| Dex | `https://dex.example.com` | add the scope `groups` |
| Microsoft Entra ID | `https://login.microsoftonline.com/<tenant>/v2.0` | turn the groups claim on; the groups come as object IDs |
| Google | `https://accounts.google.com` | none, so everyone who can use the client gets the role of **Everyone else**: only for a client whose audience is *Internal*, limited to your organization; use the claim `email` for the name |

A claim that is not in the ID token is looked for in the user information. When the provider does not give
that information, the sign-in fails and the account stays as it is.

The password and the second factor are the provider's business, so such an account has neither here.
Where the device asks to [confirm the password](TWO-FACTOR.md#confirming-the-password-for-actions-that-act-as-root),
it opens a window at the provider, which has to ask the person to sign in again and say when they did
(`auth_time`). Google cannot do that: use an account of the device for those actions. Settings backup and
restore, and importing and removing SSH keys, take the password in the same request: use an account of
the device for them.

The device's clock must be right to within two minutes, since the provider's answers are valid for a
short time.

## On the server

The settings are in `/etc/nkos/external-sign-in.json` (mode 0600), part of the settings that backup,
restore and reset handle; a clone does not get them. The passwords for the directory and the provider
are never sent to the page, and are forgotten when the server or the account they are for changes.

In `/etc/nkos/pwd` an account from outside has `!ldap`, or `!oidc:` and a digest of the person's identity
at the provider, in place of a password hash. No password matches it, in a release without this feature
either: there these accounts stay in the list and cannot sign in.

The LDAP client (`server-cpp/src/auth/ldap.cpp`) knows the simple bind, the search and StartTLS; it does
not follow referrals. OpenID Connect (`oidc.cpp`, `external_routes.cpp`) is the authorization code flow
with PKCE, `state` tied to the browser by a cookie, and `nonce`; ID tokens must be signed with a key the
provider publishes (RS, PS or ES with SHA-256, 384 or 512).

| Request | Who | Body | Answer |
| --- | --- | --- | --- |
| `GET /api/auth/methods` | anyone | | `oidc`: the name on the button |
| `GET /api/auth/oidc/start` | anyone | | leads the browser to the provider; `?confirm=1` for a confirmation |
| `GET /api/auth/oidc/callback` | anyone | | the provider leads the browser back here |
| `GET /api/auth/external` | administrators | | `ldap`, `oidc`, `redirectUri` |
| `POST /api/auth/external/ldap`, `/oidc` | administrators | the fields to change | as `GET` |
| `POST /api/auth/external/ldap/test` | administrators | `username`, `password`, `settings` | `result` (`ok`, `wrong`, `failed`), `detail`, `dn`, `groups`, `role` |
| `POST /api/auth/external/oidc/test` | administrators | the settings | an error when the provider cannot be used |

The `POST` requests need a recent confirmation of the password. `POST /api/auth/login` answers `-12`
when the directory does not answer, and `-13` when the password is right and the person has no access.

A person who is turned away sees only a short reason. The administrator finds the rest in the event log
(Settings > System > Diagnostics > Event log): which groups came, or that none did
([EVENTS.md](EVENTS.md)).
