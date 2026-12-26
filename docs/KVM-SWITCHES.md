# KVM switches

One NanoKVM can control several computers behind a KVM switch. The channels are offered in the toolbar of the remote console and on the Overview; the switch is set up in **Settings > Computer > KVM switch**. Four kinds are supported:

| Kind | How it is told a channel | Says where it is | Channels |
| --- | --- | --- | --- |
| XH-HK4401 | a serial port | yes, except protocol variant 2 | 2, 4 or 8 |
| TESmart | TCP, for the models with a LAN port | yes, when asked | 2 to 16 |
| Switched by keys | keys typed on the keyboard behind it | no | 2 to 16 |
| Switched by its button | the board's ATX outputs press the button | no | 2 to 16 |

How the computers are switched so that no input meant for one reaches another is the same for all of them and is described in [XH-HK4401.md](XH-HK4401.md): input is stopped, everything held is released on the old computer, the switch is told the channel, and input is given back only when the connected computer is known. The first nine channels have a key in the console, Alt with the digit.

## A switch that does not say where it is

After a change the input stays stopped and the console asks which computer is on the screen. **Do not ask which computer is on the screen** (`trusted`) takes the switch to have followed instead. Input then goes to the wrong computer when it did not.

When the switch's own button was used, nothing here can notice it. **Connected now** on the settings page says which computer is on the screen.

## TESmart

The factory address is 192.168.1.10, TCP port 5000. The switch has no DHCP; its address is changed with the maker's program. There is no sign-in: anyone who reaches the address can switch it.

| Frame | Meaning |
| --- | --- |
| `AA BB 03 01 <n> EE` | select port n, counted from 1 |
| `AA BB 03 10 00 EE` | which port is active? |
| `AA BB 03 11 <n> EE` | the answer: port n, counted from **0** |

Every exchange opens a connection of its own and closes it, so the maker's program can be used beside this. The switch is asked every 4 seconds, which is how a use of its own buttons is learnt. On a port above the number of channels in the setting, the input is stopped until it is back on one of them. After a command it is asked until it names the channel, for 5 seconds at most. The answer to a command itself is not used, because sources do not say what it counts from.

The frames were taken from the published command list of the 8-port model and compared with how other projects use them.

## Switched by keys

The NanoKVM's USB must be in the switch's keyboard port: that is where it listens. Many switches only take a plain keyboard there. If the keys have no effect, choose the USB composition **Keyboard and mouse only**, or carry the input over a CH9329.

Each channel has a sequence, recorded in **Channels** from the keyboard of the page or filled in from a common one for all channels (Scroll Lock, Ctrl, Num Lock or Caps Lock twice, the number, with or without Enter). In the setting it is text: presses parted by spaces, keys held together joined by `+`, named as in `KeyboardEvent.code`:

```
ScrollLock ScrollLock Digit2
ControlLeft+AltLeft Digit2 Enter
```

A sequence has 16 presses at most. `keyHoldMs` (50) is how long each is held and `keyPauseMs` (80) the pause after it. The keys are typed while all other input is stopped, so nothing gets in between. Some switches pass the keys on to the computer as well.

## Switched by its button

The pins of the ATX connector (on a Cube or Lite those of the KVM-B board) that would press the computer's power or reset button are wired to the contacts of the switch's button instead. Check the polarity and that the voltage at the button is low before connecting it.

- **One button, next channel**: the button is pressed as many times as it takes from the channel that is connected. While that is not known it is pressed once, and the console asks where that led, also with `trusted`. A switch that skips ports without a computer ends elsewhere: set the number of channels to the ports in use.
- **A button for each channel**: there are two outputs, so two channels can have one.

`buttonPressMs` (200) is the length of a press, `buttonPauseMs` (600) the pause between two. When a press fails after the output went active, the switch may have moved: the input stays stopped until the computer on the screen is confirmed. The outputs cannot press the computer's buttons at the same time: **Settings > Computer > Power** and this setting refuse each other.

## Setting

`POST /api/kvm-switch/settings` (administrators) takes, beside the fields in XH-HK4401.md: `kind` (`xh-hk4401`, `tesmart`, `hotkey`, `button`), `address`, `addressPort`, `keys1`..`keys16`, `keyHoldMs`, `keyPauseMs`, `buttonNext`, `buttonOutput` (`power`, `reset`), `button1`..`button16` (`power`, `reset` or empty), `buttonPressMs`, `buttonPauseMs`, `trusted`. A setting saved before there were kinds is an XH-HK4401.

`GET /api/kvm-switch` adds `blind` (the switch never says where it is) and `outputs`, the board's outputs with the reason why one cannot be used. `POST /api/kvm-switch/confirm` takes `id` 0 for a blind switch when nothing was asked.

## What was checked

`kvm_switches_test`: a TESmart emulated on TCP (slow, deaf and silent units, answers in pieces, its own buttons, a port the setting does not have), the exact keyboard reports of a key sequence, the count of button presses and what follows a press that fails. **None of the three was tried with a real switch.**
