# Lighting Features integration

In c17, AP forced high beam is a saved permission. While AP is engaged,
a stalk PUSH or a stalkless beam button press toggles a steady 0x3E9
decision. AP never synthesizes button taps based on lamp feedback. Switching
AP state resets pending strobe gestures. Explicit dashboard commands are
independent. AP data must be valid, engaged and no older than 3000 ms.

Rear fog pilot modes 2 and 3 require the same AP signal. On exit the module
releases its own request using a fresh BODY template, preserving a stock ON
request. Reverse lighting and the manual front fog setting remain independent.

The optional pulse horn requires 1 s of continuous MUX0 input. It stops on
release, after a 600 ms gap or at the 10 s limit. A newer RX timestamp than
the service tick does not count as a timeout.

Door hazards use the four side doors, with one second of freshness per side.
Turn priority applies only to door and reverse hazards. Mode 1 cancels each
active source until it clears. Mode 2 waits for 1.2 seconds of fresh idle lamp
feedback and resumes only outstanding requests. Stock requests, emergency
braking and EAP acknowledgements keep priority. Both settings default to off.

Dynamic Brake Light offers Off / Light press / Hard press. It uses the reference
CHASSIS 0x145 (DLC8) and 0x39D (DLC5) pedal decoders and original state machine,
with fresh gear D and speed >8 km/h. Sensor samples expire after 300 ms;
gear/speed expire after 500 ms. It raises only BODY 0x3E9 d2 bit6. On release,
the original received brake bit is restored; the vehicle's own request is preserved.
Hazard and headlight requests in d0 are never changed. Body templates expire
after 1500 ms; stalk templates after 200 ms. Both require valid checksums.

All sends use the final TX barrier and physical BODY bus, respect administrative
hold / passive USB mode / controller availability / recovery epochs / applicable
idle admission, and never mutate a received buffer. Only a successful
enqueue advances TX counters and pending PUSH counts. Settings use the existing
features namespace, key lighting, and are cleared by existing reset operations.
The extra task runs every 5 ms; all three physical RX routes feed the observer.

GET /api/lighting/stats reports settings, AP/run state and enqueue counters.
POST /api/lighting/update accepts apForcedHighBeam=0|1 and/or dynamicBrakeMode=0|1|2.
An unsupported BODY transmit path returns 409 for light requests.

The screenshot's 0x259 conflicts with the supplied implementation: the actual
DAS_bodyControls frame is 0x3E9. Brake bit assignments/thresholds and lamp behavior
are inherited from the supplied reference, whose comments explicitly mark the
pedal mapping as requiring vehicle verification. Local tests prove code behavior,
not vehicle acceptance or physical lamp operation.

Host verification (from the project root, Linux/WSL with g++):

```sh
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined -I . tests/test_lighting_runtime.cpp -o /tmp/p4_lighting_test
/tmp/p4_lighting_test
```
