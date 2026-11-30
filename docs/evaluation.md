# Evaluation and observability

Separate deterministic software correctness, agent task quality and resource benchmarking. References: [ADK](https://google.github.io/adk-docs/), [Pydantic Evals](https://pydantic.dev/docs/ai/evals/evals/), [LangSmith](https://docs.langchain.com/langsmith/) and Amber trace replay. Investigate mock model/tool traces, fault injection, lifecycle model checking, mutation testing and replay; live-model evaluations should record model/version/settings and repeated trials. Measure task success, tool trajectory, policy violations, latency, bytes/tokens/cost, peak heap/stack and code size. Redact secrets and sensitive context; bound event queues and logging. Compare minimal and extended profiles on hosted and constrained AROS; 4 MiB is an exploratory target, not a claim. No benchmarks performed in this research round.

## Learning evaluation

Compare frozen/no-learning baselines with sequential learning, held-out transfer, irrelevant experience and regression tasks. Measure improvement and negative transfer separately from retention, and include learning cost. See continual-learning.md.
