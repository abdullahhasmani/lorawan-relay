Relay ADR Showcase
===================

What
----

`relay-adr-showcase.cc` is a self-contained example that demonstrates the LoRaWAN relay
with Adaptive Data Rate (ADR) optimization on the relay→end-device link. The example
is intentionally simplified: it uses synthetic per-device metrics to showcase ADR
recommendations, LinkAdrReq MAC command generation, and network-level performance
reporting.

Why
---

The example is useful for demonstrations and presentations where reproducing the
full network stack isn't necessary. It shows:

- Per-device RxPower monitoring
- SF recommendations (SF7–SF12)
- LinkAdrReq generation (0x03) and command byte formatting
- Airtime reduction and network efficiency gains

Quick build & run
-----------------

From the repository root:

```bash
# Build the example (cmake-cache is the configured build directory)
cd ns-3-dev
cmake --build cmake-cache -j 7 --target ns3.45-relay-adr-showcase-default

# Run the example (6s quick run)
./build/src/lorawan/examples/ns3.45-relay-adr-showcase-default --time=6

# Save output to file for analysis
./build/src/lorawan/examples/ns3.45-relay-adr-showcase-default --time=6 > build/reports/relay-adr-showcase-output.txt 2>&1
```

Where to find results
---------------------

- Example source: `src/lorawan/examples/relay-adr-showcase.cc`
- Output (captured): `build/reports/relay-adr-showcase-output.txt`
- Presentation notes: `PRESENTATION_SLIDE_DECK.md`
- Detailed documentation: `RELAY_ADR_SHOWCASE_DOCUMENTATION.md`

Notes
-----

- This example uses synthetic metrics for ADR generation. In a full simulation you
  would install real LoRa PHY/MAC devices (via `LoraHelper`, `LoraPhyHelper`,
  `LorawanMacHelper`) and trigger ADR updates on actual packet reception events.
- If you want a realistic network run, uncomment or re-integrate the LoraHelper
  device creation and ensure `LoraPhyHelper::SetDeviceType()` is called before
  `Install()` for ED and GW nodes.

Contact
-------

If you want additional features (e.g., multi-relay, network-server integration,
command acknowledgements), open an issue or request and I'll iterate further.
