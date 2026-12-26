# Task 03: Network-connected device

An ESP32 (simulated in Wokwi) reads temperature and humidity from a DHT22 and publishes them over MQTT. It reconnects on its own and keeps readings while offline.

## How to run
1. Create a new ESP32 project on https://wokwi.com.
2. Copy in `sketch.ino`, `diagram.json` and `libraries.txt`.
3. Change `TOPIC` in `sketch.ino` to something unique.
4. Start the simulation and open the serial monitor.
5. Open an MQTT web client (e.g. https://www.hivemq.com/demos/websocket-client/), connect, and subscribe to the same topic.

## Test offline mode
Press the red button to cut the network. Wait about 20 seconds, then press it again. The stored readings are sent first, in order (check the `seq` numbers).

## Decisions
- **Buffer:** ring buffer of 50 readings (about 150 s at one reading every 3 s). When full, the oldest is dropped.
- **Reconnect:** timed retries using `millis()`, WiFi every 10 s and MQTT every 5 s. An MQTT connect attempt can still pause the loop for a few seconds.
- **Ordering:** every reading goes into the buffer first and leaves only after `publish()` succeeds.

## Limitations
- The buffer is in RAM, so it is lost on reset.
- Publishing uses QoS 0, so a message can be lost if the link drops before it is detected.
- The broker is public, so do not send private data.

## Evidence
Add screenshots here: serial monitor during the offline test, and the MQTT client receiving the messages.
