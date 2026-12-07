#pragma once

// The webcam's microphone for the computer: the browser's microphone, presented to the computer as the playback
// side of the gadget's UAC1 function ("NanoKVM Audio", present with the webcam). While a browser is connected,
// usb-audio-capture --play owns the card's playback PCM; this bridges the browser to it.
//
// WS /api/vm/usb/microphone, admin. Text from the server: "on" when the computer starts recording, "off" when it
// stops (the current state first). Binary from the browser: 48 kHz mono S16LE samples, an even number of bytes of up
// to 100 ms per message. The newest browser takes the microphone over; the previous one is closed with 4001.

#include "http/router.hpp"

namespace nkos::usb::microphone {

void add_routes(http::Router &router);

// Lets go of the function's ALSA card before the gadget changes (loop thread): the browser is closed with 1012.
void stop();

} // namespace nkos::usb::microphone
