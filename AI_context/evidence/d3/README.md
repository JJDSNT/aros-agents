# D3 evidence provenance

The build and verification commands are in [build-d3.md](../../../docs/build-d3.md). The hosted image, matching developer headers, genmodule and GCC 10.5.0 are the accepted D1 inputs from AROS revision `cf305037adbc34dbe47cc1777f2a560eda58232d`. The default guest RAM is 256 MiB. The generative runs use a copied 384 MiB guest for two language sessions. [D1 checksums and SDK](../d1/provenance.md)

| Artifact | SHA-256 |
|---|---|
| Final cognitive `agents.library` | `146a4fedb09263486f070fb91f8c0eb6c8e74a3037df8939d1ee13025bf7f578` |
| v4 production inference build | `a524c174bda33d61dd161ed7a6f42933dc0810c2d5a31bd6b6a656b6d6ce62ee` |
| v4 build without the generation backend | `4742b1dcd14940cc2230a6e50f265aeb87c469759e303a937df2b8eb498ed11d` |
| v4 allocation-fault build reused from E4 | `89a2e2ba2c4643e61fa86c54e07bd068dd98c16baa734019ed7f491f5a493cd3` |
| SmolLM2 Q4_K_M GGUF | `8030f04528538d47bda434f6f0bdf3952c40a58123e4d5e755332f23731a8684` |
| Synthetic LIF fixture | `82d4865553d400e32e4ad0411b322abf5d7360dc9a3642c98c819eef19c86d1f` |

The production and no-language v4 builds used a scratch archive of `814229f` and the pinned sibling E1 builder with its original ncnn archive and hosted GCC inputs. The production profile linked the previously built static AROS llama.cpp b6500 runtime. The no-language profile omitted both llama build variables. The initial native load probe used the existing allocation-fault build and never submitted a neural request. The inference SDK is MIT and the model follows the E4 Apache-2.0 qualification. No external binaries or weights are stored here. [Sibling E4 build](https://github.com/JJDSNT/aros-inference/blob/814229f/tests/e4/README.md) · [Inference license](https://github.com/JJDSNT/aros-inference/blob/814229f/LICENSE)

The paired generation and SNN measurements use separate hosted boots, with guest timings recorded in their original ticks. The `generation-comparison` and direct logs use the measured common successful workload. The production module was subsequently hardened for separate receipt recovery and uncertain close. The final generation, standalone absence, held receipt and adaptive cases were checked with the final module revision. The D1 and legacy D2 measurement logs exercise the integration candidate immediately before that hardening. The final D1 core object is byte-identical to the v2 baseline. [Linked-object audit](final-link.log)
