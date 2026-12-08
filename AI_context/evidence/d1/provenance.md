# D1 hosted x86_64 evidence

The source checkpoint is `50329a8`. The measured final native artifacts use the longer-batch client from that checkpoint. The initial behavior run used the same production core and shorter client measurements. The later reverse-order verifier and host stubs do not change the native binaries. See the [build recipe](../../../docs/build-d1.md) and [acceptance report](../../../docs/d1-acceptance.md).

| Hosted AROS input at `cf305037adbc34dbe47cc1777f2a560eda58232d` | SHA-256 |
|---|---|
| `AROS/boot/linux/AROSBootstrap` | `74215e21e65cef85288eb14c7d0bd70329dd4822da8fd0c0ede7a8ebbf98dedc` |
| `AROS/boot/linux/kernel` | `8243593a68994c575525420ed2e8b246e73d1e0c40f1476e17cf57769eafb9b1` |
| `tools/genmodule` | `208c3c97a8c635fa7ec153fb8600984dbe6fc924e91fbc38f23f0170ea43a8d3` |
| `AROS/Developer/lib/libautoinit.a` | `1e7ddc2d61a4b9f8643247bbbb697018a8520add8323b613d929ff21ad909554` |

| Build output | Observed SHA-256 |
|---|---|
| `stage/Libs/agents.library` | `5d8543446c38c39723bed5c2d31e56d90009a0de585e14025b6c1ac7a8f19f52` |
| `stage/C/agentstest` | `072b82924830c283ef38af3686e3b7ea6b3eb917fd3aa1c0a5dd35548b38dfe1` |
| `stage/C/agentsdirect` | `be89a8ca764e917633dc336a3572c149e4a20431e645261d521ccf5fcfa1c388` |
| `fault/Libs/agents.library` | `7f6815484732815fa22fc45a8cffa62dba914dbd1a5808b90b256d0594e0d38b` |
| `fault/C/agentstest` | `9da7ec0142a22edbfef13a59e17d5880f650b4175fcb71752607513125a3f666` |

Genmodule records the build date. These fingerprints identify the measured artifacts. The logs record both client assertions and hosted console startup. Raw values are retained in ticks and bytes.
