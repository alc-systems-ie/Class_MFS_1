# Wi-Fi hub on the nRF7002 DK (HUBW-1126-00003): relay MFS reports to the cloud NM — design

Status: draft for owner approval, 2026-11-26.
Inputs: the server team's brief "CLASS NM – Hub DK firmware hand-off (MQTT)" (Claude Doc, 2026-11-26);
`2026-11-24-event-reports-design.md` §4 (the report on air) and §6 (hub relay); `class_hub` (the existing DK hub).

## 1. Intent

The first end-to-end test with the **real sensor**: MFS1-1126-0000A, beside the hub, sends its event reports over
Bluetooth; the nRF7002 DK hears them and passes them, **unread**, to the cloud Network Manager's MQTT broker over
Wi-Fi. The NM, which holds the device keys, decodes them and updates 0000A.

**Owner rule (2026-11-26): no hub holds keys to decrypt MFS messages. Decoding is the Network Manager's job.** The
hub may check that a message is in the right *format*, nothing more.

## 2. Goals, non-goals, anti-goals

Goals:
- Join Wi-Fi and connect to the NM broker over MQTT/TLS with the hub's own credentials, as the brief specifies
  (host, port 8884, TLS ≥ 1.2, SNI + hostname check, ISRG Root X1, client ID = username = hub serial).
- Relay every report-shaped advert to `CLASS/HUBW-1126-00003/uuid`, promptly, surviving short outages.
- Keep the Wi-Fi password and the broker password in secure storage (owner), never in the image, a log or argv.
- Resist flooding (§6): identical floods cost nothing; distinct floods are made expensive and visible.

Non-goals: commands from the NM through the hub; the nRF9151 hub (HUBC-1126-00002); LoRa/NTN; product hardware;
a debug-locked build (the DK stays unlocked for development).

Anti-goals — the design has failed if:
- the hub holds any MFS key or derived key, or tries to decrypt or identify a report;
- a secret appears in the firmware image, a log line, the console echo, a repo or a command line;
- a flood makes the hub lose reports **silently**.

## 3. Approaches

- **Hub decodes and publishes `Fired` to `CLASS/<MFS serial>/Event`** (the brief as written). Needs the MFS report
  key on the hub. **Rejected by the owner**: no hub holds MFS keys.
- **Hub relays raw report UUIDs; the NM decodes** (event-reports design §6). **Chosen.** The NM needs a change
  (§8); in exchange the report's own counter gives the NM exact duplicate and replay rejection, which the brief's
  plain `Fired` lacked (its open question on event IDs).

Storage for secrets: console + flash settings, or TF-M Protected Storage. **Owner chose secure storage.**

## 4. Firmware

New sibling repository **`class_hub_wifi`** (my call: the ALC `alc_hub_wifi` carries BLE-gateway and CareFree work
this needs none of; its Wi-Fi station and MQTT/TLS modules are the starting point, copied and adapted). ALC house
style (C++20, `alc` namespace), host tests in the `class_hub` pattern (`make test`, g++, mock ports).

Board target **`nrf7002dk/nrf5340/cpuapp/ns`** (TF-M, needed for Protected Storage), NCS v3.2.4.

### 4.1 Boot and connection

1. Load the hub serial (Kconfig `CONFIG_CLASS_HUB_SERIAL`, default `HUBW-1126-00003`; not secret).
2. Read the Wi-Fi and broker credentials from Protected Storage. Missing → log which (never the value), stay
   offline, keep scanning and queueing, and wait for provisioning (§5).
3. Bluetooth: continuous passive scan (window = interval), started at boot and independent of Wi-Fi.
4. Wi-Fi station connect → DHCP → SNTP (UTC; `pool.ntp.org`, re-synced every 4 h, as in `alc_hub_wifi` — my call).
5. MQTT 3.1.1 over TLS to `class-nm.alc-systems.ie:8884`, keep-alive 60 s, clean session. ISRG Root X1 is compiled
   in (public). CONNACK "not authorised" is logged as such and retried slowly (5 min), not hammered.
6. Any drop (Wi-Fi, TCP, TLS, MQTT) → reconnect with backoff 5 s doubling to 60 s; the queue (§4.3) keeps filling.

Wi-Fi/Bluetooth coexistence on the DK is enabled (nRF70 + MPSL coexistence). **Risk:** a fired report is a 100 ms
burst of ~5 adverts at 20 ms; Wi-Fi traffic can cost Bluetooth receive time. Measured on the bench (§9).

### 4.2 Format check (the only check the hub makes)

Reused from `class_hub` `ExtractReportUuid()` unchanged, with its host tests: accept only a **non-connectable
undirected** advert whose data is exactly **18 bytes: one Complete List of 128-bit Service UUIDs holding one UUID**.
Copy the 16 bytes in air order. Phone commands are connectable and fail this check; the hub cannot tell a report
from a fob FIRE or a stranger's advert of the same shape, and does not try.

### 4.3 Relay

- **Topic** `CLASS/<hub serial>/uuid`, QoS 1, retain off. One message per UUID.
- **Payload** — identical to `class_hub`'s bridge, so `class_nm` and the cloud NM read both hubs the same way:
  `{"uuid": "<32 lower-case hex, air order>", "rssi": <dBm>, "utc": <epoch seconds, float>, "utc_known": <bool>,
  "hub": "<hub serial>"}`. `utc` is when the hub **heard** it; `utc_known` is false if SNTP had not yet succeeded,
  and then `utc` is the publish time.
- **Queue:** a RAM ring of **256** entries (uuid, rssi, heard time). Drained oldest first while connected; an entry
  leaves the ring only on PUBACK (resent otherwise). Full → drop the oldest and count it. Lost on a hub reset (my
  call: the hub is mains-powered; a flash ring as in `class_hub` adds wear and flood exposure for little gain).
- Late delivery is harmless now: the NM's per-device counter floor rejects anything already handled.

### 4.4 Indication (my call)

LED1: Wi-Fi up. LED2: broker connected (blinks while retrying). LED3: one short flash per relayed UUID.
Logs over the DK's console (`/dev/cu.usbmodem…3`, VCOM1): states, counts, never a secret.

## 5. Secrets and provisioning

- **Protected Storage** (TF-M PSA PS, `psa_ps_set`/`psa_ps_get`) holds three items: Wi-Fi SSID + password
  (+ security type), and the broker password. UIDs fixed in one header. The bench network (TheBestEver) is
  **WPA2-PSK**, proven on this DK on 2026-11-26 with the Wi-Fi shell sample (5 GHz, DHCP, NM host resolves);
  PSK only — no enterprise or captive-portal support.
- **Provisioned over the serial console**, once: `hub wifi set` and `hub broker set` prompt for values with
  **obscured input** (Zephyr shell obscure mode), so nothing is echoed or kept in shell history. `hub secrets clear`
  removes them. **No command reads a secret back**; `hub status` says only "set" / "missing".
- Zephyr's shell has no interactive prompt: each `set` command switches the shell to obscured echo and takes the
  next line(s) as the value. **`CONFIG_SHELL_HISTORY=n`**, so nothing is kept in history (my call). A secret is
  never accepted as a command argument.
- Changing a value takes effect on the next connect attempt (no reflash).
- **Caveat:** Protected Storage on an unlocked DK resists casual reading of flash, not an attacker with a debug
  probe. A product hub must lock its debug port; the DK will not.

## 6. Flood resistance (owner, 2026-11-26)

1. **Identical messages:** a 60 s de-duplication table (`class_hub`'s `UuidDeduper`, raised to **128** entries so a
   distinct flood cannot evict a repeating UUID cheaply). Repeats are dropped before the queue. A replayed real
   report is also dropped by the NM's counter floor.
2. **Distinct report-shaped messages** cannot be told from real ones without keys, so the hub **relays generously**:
   a token bucket of **300 per minute, burst 300** (`class_hub`'s `UuidRateLimiter`, constants raised; it rationed
   to 30/min to protect flash, which this hub does not write). The NM checks each against its expected-ID table
   cheaply.
3. **Visible:** every 60 s, publish `CLASS/<hub serial>/status` (QoS 1, retain off):
   `{"hub", "utc", "utc_known", "uptime_s", "heard", "duplicates", "relayed", "dropped_rate", "dropped_queue",
   "wifi_rssi"}`, counts since the previous status. The NM can raise "hub flooded" from `dropped_*` or an abnormal
   `heard`.
4. Out of reach: anyone can jam 2.4 GHz outright. Several hubs hearing one MFS is the remaining defence.

(Earlier in the discussion I mentioned batching several UUIDs per message; at ≤ 5 messages a second one message per
UUID is fine and keeps the payload identical to `class_hub`'s. My call.)

## 7. Bench verification aid

Kconfig `CONFIG_CLASS_HUB_ECHO` (default on for the DK): the hub subscribes to its own `CLASS/<hub serial>/uuid` and
logs each message the broker hands back — proof the broker accepted the publish, before the NM decodes anything.
(The brief's topic table already grants a hub **publish and subscribe** on `CLASS/<own serial>/...`.)

## 8. Server team changes (to send as an update to their brief)

- Subscribe to `CLASS/+/uuid` from hubs; decode with the device keys as in event-reports design §4 and §7
  (`reportId` table per device and generation, window 1024, floors persisted); map events to the NM's state
  (`fired from command` / `fired from motion` → fired and locked; `activated` / `deactivated`; `low battery`).
- Hubs no longer publish `Fired` to `CLASS/<MFS serial>/Event`; the ACL must allow each hub to publish
  `CLASS/<own serial>/uuid` and `/status` (the brief already reserves own-serial topics for the hub).
- The hub's `hub` field and the topic name the hub; the NM should record which hubs heard each report.
- Decide what the NM does with `/status` (flood alarm).
- 0000A's current report generation (`g`) is in `secrets/MFS1-1126-0000A.conf`; the NM needs it with the device
  secret it already has.

## 9. Acceptance (bench)

1. Flash; provision Wi-Fi and the broker password over the console. Status shows both "set".
2. Hub joins Wi-Fi and the broker. Without a password issued yet: CONNACK "not authorised" proves port 8884 is open
   from outside (the brief's open question).
3. Arm 0000A with the iPhone → after the 10 s exit delay the **activated** report is relayed; echo (§7) shows it.
4. Disarm → **deactivated** relayed. Fire (FIRE command or motion, owner's choice) → **fired** relayed.
5. Each real report relayed once (the burst's ~5 copies de-duplicated); catch rate over 20 arm/disarm cycles with
   Wi-Fi busy — target 20/20.
6. Flood: a second board advertising distinct report-shaped UUIDs at > 300/min → `/status` shows `dropped_rate`;
   an identical-UUID flood shows only `duplicates`; a real report during a < 300/min flood still gets through.
7. Pull Wi-Fi for 2 min, arm/disarm meanwhile, restore → queued reports delivered with their heard times.
8. Once the NM decodes (§8): 0000A's state on the NM follows steps 3–4.

## 10. Order of work and risks (my calls)

1. **Skeleton spike first:** an empty `nrf7002dk/nrf5340/cpuapp/ns` image with Wi-Fi + Bluetooth + TF-M PS + mbedTLS
   that builds, boots, joins Wi-Fi and completes a TLS handshake to `:8884`. This settles both the ns RAM/flash
   budget and whether port 8884 is reachable from the bench, before the relay work. **If it does not fit in ns, stop
   and ask the owner** — the non-secure-storage fallback contradicts the owner's choice and is not pre-approved.
2. Relay, de-duplication, rate limit, queue, status (host-tested pure logic, then on target).
3. Provisioning shell.
4. **Flood tool** for acceptance 6: a small new bench app on the spare nRF54L15 key-test DK (J-Link 1057755043)
   that advertises distinct or identical report-shaped UUIDs at a chosen rate. Never the live hub DK (1057733814).

Preconditions: MFS1-1126-0000A was flashed through `tools/flash_device.sh` on 2026-11-26 (locked, protocol 0x05,
report generation 1), so it sends reports; Acceptance 4's firing is the owner's choice of FIRE command or motion.

## 11. Left to the builder

Module split, thread layout, exact Kconfig, PS UIDs, the shell command syntax beyond §5, LED timings, backoff
details within the stated bounds.
