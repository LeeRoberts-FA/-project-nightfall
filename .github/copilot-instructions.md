# Project Nightfall — Copilot instructions

Read PRODUCT.md first. Unreal Engine 5.8 and native/ProjectNightfall.uproject are the only Nightfall development and release target. The existing browser game is a read-only migration reference: do not modify its Node/Three.js code, Render service, or release settings. This scope applies to Nightfall agents only.

- Reuse existing native source, assets, build scripts, and agent profiles. Keep asset licenses and credits; coordinate one writer per asset. Do not create parallel projects or run unattended workers.
- Preserve host authority and existing checkpoint behavior. Run focused portable tests, then build/package with the matching UE version and test the actual level on two physical clients. A portable pass is not a packaged build, editor verification, or platform certification.
- Unreal MCP is optional and must remain local on the machine running the matching Editor. Only use the official Editor endpoint after the owner-approved project is open. Start with initialize, tool discovery, and a read-only check against the loaded map. Do not expose an unauthenticated Editor endpoint, grant broad tool access, or write editor assets through it without the required approval.
- Use the existing Impeccable skill for native UI critique if available; implement changes in Unreal and validate in the rendered build, not a web mockup.
- Use a focused draft PR. No auto-merge, deployment, engine upgrade, new paid service, or change to credentials or host configuration.
