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
state, screen preview, keyboard LEDs, input capabilities, power state, device information) and the
account's own routes (sign-out, password, second factor, idle sign-out). Everything else answers HTTP
403 to a viewer. Routes for administrators stay theirs.

The roles are stored in `/etc/kvm/pwd` as `admin`, `user` and `viewer`. A release without the viewer
role refuses an account file that has one, so before a downgrade change viewers to another role.
