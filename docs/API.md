# API for programs

The web interface talks to the device over HTTP, and a program can do the same: read whether the computer is on, take a picture of its screen, press its power button, mount an image.

## Tokens

**Settings → System → Users and security → Users → API tokens → Create a token.** Give it a name, a role and a time it is valid for. The token is shown once; the device keeps only its SHA-256. A program sends it with every request:

```sh
curl -H "Authorization: Bearer nkt_…" https://nanokvm.local/api/vm/hdmi
curl -H "Authorization: Bearer nkt_…" -H "Accept: image/jpeg" -o screen.jpg https://nanokvm.local/api/vm/screen/preview
```

A program that knows only a user name and a password can send the token as the password of HTTP Basic, with any user name. That is enough for the MJPEG stream, `/api/stream/mjpeg`, in a monitoring panel.

| Role of the token | Can |
| --- | --- |
| **Viewer** | read the state of the device and the computer, take pictures of the screen, watch the streams |
| **User** | also press the power and reset buttons, type, send Wake-on-LAN |
| **Administrator** | also change settings and mount images |

A token belongs to the account that made it and never has more rights than that account: a viewer's token stays a viewer's. It stops working when the account is disabled or deleted, and when it is deleted itself, which also closes the streams it has open. It keeps working after a change of the account's password. The sign-out after inactivity does not apply to it.

No token can use the routes that ask people to confirm their password: the terminal, uploading and running scripts, importing and removing SSH keys, backup and restore of the settings, the firewall and accounts. Nor can it make other tokens. The device refuses such a request with HTTP 401 or 403.

Send tokens over HTTPS only: over HTTP anyone on the way can read them. There can be 64 tokens. They are in `/etc/nkos/api-tokens.json`, which settings backups carry with the accounts.

Redfish, IPMI and the MCP server have their own credentials: see [Redfish and IPMI](BMC.md) and [MCP](MCP.md).

## Description of the routes

The device serves an OpenAPI 3.1 description at `/openapi.json`, for client generators and for Postman or Swagger UI. It covers the routes programs use most. The other routes belong to the web interface and can change between releases.

Every JSON answer has `code`, `msg` and `data`. `code` is 0 on success. Most errors also come with HTTP status 200, so check `code`.

While a browser has the input of the computer, typing and the power buttons answer with code -4.
