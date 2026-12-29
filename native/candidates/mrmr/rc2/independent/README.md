# MRMR P0 adaptive deadline scheduler (host candidate)
Optional shared per-tick scheduled-record allowance with hard obligations always emitted. The old per-observer schedule function is left as default (null policy); the three unchanged original core/UDP/pressure outputs match RC1 byte for byte. Adaptive mode pools otherwise unused soft capacity, services earliest due normal records, and rotates the observer tie-break after every normal grant. Bounded extra per observer. When urgent obligations alone exceed the configured cap, emit all urgent obligations, zero normal records, and explicitly count the hard excess. This is a record-count bound, not a packet/byte/CPU guarantee; snapshots, events, protocol headers and retransmissions are separate. No deadline horizon altered, no urgency weakened, no state ownership/event changes.

600-step deterministic equal-obligation tests:
- Idle remote peer, same total cap13: overdue records 4060 -> 18 (99.56% reduction).
- Both active, same cap13: overdue 4130 -> 236 (94.29% reduction).
- Cap20 (increased capacity): 78 overdue; no perfect deadline guarantee.
- 32 principals, overloaded 8-record cap for 600 ticks: all exactly 150 normal grants, 4,800 total; maximum debt 30 ticks, so fairness isn't a guarantee of deadline satisfaction.
- 32 principals x 32 near-field matter records: all 1,024 urgent delivered with cap8 and explicit hard excess1,016, no normal records.
- O2 and UBSan output exact. Earlier rotating-per-tick tie had 144–152 service across 32; per-grant rotation now 150 each.
Independent real two-client loopback TCP test, final candidate: old 227 ticks, 503 overdue; adaptive cap13 227 ticks and 218 overdue (56.7% reduction) with both clients' application payload 63,556 ->64,063 bytes (+0.8%), max scheduled records still13. Host timing not a controlled CPU improvement; p95 311.661us vs307.134us. Cap20 test 224 ticks,89 overdue, max20 and64,787 application bytes. All existing functional checks pass. Only local host, no real WAN/PS4/native TEEF client.
The initial adaptive state is noncanonical scheduling metadata; after durable restart cache and fairness cursor start fresh and client baselines resynchronise. Existing gameplay/canonical event history must not depend on the exact allocation order. The RC2 durable merge has a separate proof.
