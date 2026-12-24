# Accounts and roles

An administrator adds accounts in **Settings → Account → Users** and gives each one a role:

| Role | Can |
| --- | --- |
| **Administrator** | everything: settings, accounts, updates, media, terminal, scripts, the assistant |
| **User** | use the computer: keyboard, mouse, paste, shortcuts, power and reset, Wake-on-LAN |
| **Viewer** | watch the screen and hear its audio; change its own password and second factor |

A viewer sees the remote console without the keyboard, mouse, power and Wake-on-LAN buttons, and the
start page without the power button. It never takes control: its page cannot become the controlling
one, and keyboard and mouse input from it is dropped. Changing an account's role signs out its open
sessions.

People can also sign in with an account they have elsewhere:
[LDAP and OpenID Connect](EXTERNAL-SIGN-IN.md).

## On the server

A route is closed to viewers unless it is marked for them (`auth::viewer_guard()` in
`server-cpp/src/auth/session.hpp`). The marked routes are the video streams (MJPEG, WebRTC, H.264
Direct, audio), the reads of the host's state the console and the start page show (video and HDMI
state, screen preview, keyboard LEDs, input capabilities, power state, the KVM switch's channel, device
information, date and time) and the account's own routes (sign-out, password, second factor, idle sign-out). Everything else answers HTTP
403 to a viewer. Routes for administrators stay theirs.

The roles are stored in `/etc/nkos/pwd` as `admin`, `user` and `viewer`. A release without the viewer
role refuses an account file that has one, so before a downgrade change viewers to another role.

## Active sign-ins

**Settings → System → Users and security → Users** lists where the account is signed in: the browser
or program, the address of its last request, when it was last used and when it signed in. An
administrator sees the sign-ins of every account. **Sign out** ends one of them, **Sign out others**
all of the account's own but the one in use, also those that are not in the list.

An ended sign-in is refused from that moment, its video, input, terminal and event connections close,
and it stays ended after a restart. The other sign-ins of the account are not touched. A shell it left
running waits for its account as after a closed page (the terminal menu shows the running
shells). Ending a sign-in does not change the password: when somebody else knew it, change it too, which
ends all sign-ins of the account.

The list is `/etc/nkos/sign-ins.json`, not part of a settings backup, and keeps the 128 sign-ins used
last; one that leaves the list stays valid. A sign-in made before this list existed appears with its next
request. Redfish, IPMI, SSH and the MCP key have their own sign-ins and are not listed. API tokens
([API.md](API.md)) are not sign-ins either: **Sign out others** leaves them, delete a token to end it.

The routes are `GET /api/auth/sign-ins`, `DELETE /api/auth/sign-ins/{id}` and
`POST /api/auth/sign-ins/end-others`.
