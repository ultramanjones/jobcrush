# Model Guide

The Captain reads this before choosing a model and an effort level for each crew role.

Last full check: November 29, 2026.
This goes out of date fast. Prices and models changed several times in November 2026 alone. Refresh it on a schedule. Every number below carries the date it was checked.

## How to read the labels

- **VETTED**: an official price list or official documentation.
- **EARLY ESTIMATE**: a number someone measured and posted. Used only when the person said what they measured, on what work, over what dates. Trust it less. Replace it when a vetted number appears.
- **GAP**: no usable number was found. The Captain should not invent one.

## The rule for choosing

Use the weakest model and the lowest effort that can do the job well. Raise them only after work has failed review, and only up to the limit on the crew sheet.

---

## Part 1. Claude models

A ship on the Claude Translator can use these as crew.

### Prices

Dollars per million tokens. A token is a piece of a word. Input is what the model reads. Output is what it writes.

| Model | Input | Output | Cost next to Sonnet | Label | Source, date checked |
|---|---|---|---|---|---|
| Haiku 5.5 | $0.10 | $0.50 | 1/20 | VETTED | Anthropic pricing page, Nov 29 2026 |
| Sonnet 5.5 | $2 | $10 | 1x | VETTED | same |
| Opus 5.5 | $4 | $20 | 2x | VETTED | same |
| Fable 5.2 | $8 | $40 | 4x | VETTED | same |

Haiku 5.5 costs $0.50 input and $2.50 output when one request reads more than 100,000 tokens. Keep Haiku briefs short.

These are prices for paying by the token. On a subscription plan nobody is billed per token. The "cost next to Sonnet" column is a starting guide to how fast each model uses a plan, and nothing more. The one measurement found so far shows Fable using a plan faster than its price alone would predict. See the usage table below.

### Effort levels

Effort is how hard the model thinks before it answers. Higher effort gives better work on hard problems and uses more.

| Model | Levels | Default | Label | Source, date checked |
|---|---|---|---|---|
| Haiku 5.5 | low, medium, high, xhigh, max | medium | VETTED | Claude Code model configuration docs, Nov 29 2026 |
| Sonnet 5.5 | low, medium, high, xhigh, max | medium | VETTED | same |
| Opus 5.5 | low, medium, high, xhigh, max | medium | VETTED | same |
| Fable 5.2 | low, medium, high, xhigh, max | high | See note | same |

Note on Fable 5.2: the documentation lists these levels and this default for Fable 5.1 and Fable 5. On the day of this check it did not yet list 5.2 by name. Treat the 5.2 line as likely, not confirmed.

How much more usage each step of effort costs: **GAP**. No measured number was found. Until one is, assume each step up costs noticeably more and choose the lowest level that works.

### How fast each model uses a subscription

| What | Number | Label | Source, date |
|---|---|---|---|
| Fable may use at most half of the weekly limit on Max and Ultra plans | 50% | VETTED | Claude Help Center, "Claude Fable models on your plan", Nov 29 2026 |
| On Pro, Fable is paid for with usage credits, not the plan | n/a | VETTED | same |
| Share of the Ultra weekly limit used by one hour of Fable 5.2 coding | 3.0% typical, 8.4% heavy | EARLY ESTIMATE | MulletIQ, measured Oct 19 to Nov 27 2026 |
| Share of the Ultra weekly limit used by one hour of Opus 5.5 coding | 0.7% typical, 2.0% heavy | EARLY ESTIMATE | same |
| Hours of Fable 5.2 before the Fable limit is reached, Ultra | about 17 per week | EARLY ESTIMATE | same |
| Hours of Fable 5.2 before the Fable limit is reached, Max | about 8 per week | EARLY ESTIMATE, weaker | same. The author did not measure Max. This is the Ultra number scaled. |
| Sonnet 5.5 and Haiku 5.5 share of weekly limit per hour | none | GAP | |

About the MulletIQ numbers: one person's coding work in Claude Code, on two Ultra accounts, with the usage meter read every 30 minutes. 37 hours of Fable and 155 hours on other models. The effort level was not stated. One person's work is a small sample. A ship's crew may use more or less per hour.

What the estimate tells the Captain: by this measurement an hour of Fable used about four times as much of the weekly limit as an hour of Opus (3.0% against 0.7%). The price list says Fable costs twice what Opus costs. So an hour of Fable did about twice as much token work as an hour of Opus, on top of the higher price. Plan for Fable to cost a plan about four times what Opus costs for the same hours, not two.

### Starting guidance for roles

This is judgment, not measurement. The first ship will show where it is wrong. Record corrections in the ship's `LESSONS.md` and bring them back here.

| Kind of work | Start with |
|---|---|
| Sorting, renaming, checking a list, filling a simple template | Haiku, low |
| Routine writing and routine code from a clear brief | Sonnet, medium |
| Design decisions, hard debugging, work with many parts | Opus, medium |
| Reviewing a final deliverable | Opus, high |
| The hardest reasoning, where a wrong answer is costly | Fable, only if the Owner's plan covers it |

---

## Part 2. OpenAI models

For reference. A Claude ship cannot use these as crew. They become usable when a Translator exists for an OpenAI tool.

| Model | Input | Output | Effort levels | Label | Source, date |
|---|---|---|---|---|---|
| GPT-6 Astra | $10 | $50 | low to max | VETTED, see note | price trackers quoting OpenAI's models page; one reports the page as of Nov 15 2026 |
| GPT-6.1 Sol | $2 | $10 | none to max | VETTED, see note | same |
| GPT-6.1 Terra | $1 | $5 | not checked | VETTED, see note | one tracker, Nov 2026 |
| GPT-6 Luna | $0.10 | $0.50 | none to max | VETTED, see note | several trackers |

Note: these are official list prices, but read through price-tracking sites, not from OpenAI's page directly. One tracker shows Astra at $8 and $40. The others show $10 and $50. Read OpenAI's page directly at the next refresh.

Messages per five hours on the ChatGPT Plus plan in Codex, OpenAI's coding tool:

| Model | Messages per 5 hours | Label | Source, date |
|---|---|---|---|
| GPT-6 Astra | 5 to 45 | EARLY ESTIMATE | OpenAI's own published ranges, as relayed by Agentpedia, checked Oct 28 2026 |
| GPT-6.1 Sol | 15 to 160 | EARLY ESTIMATE | same |
| GPT-6 Luna | 350 to 3,000 | EARLY ESTIMATE | same |

OpenAI calls these ranges estimates and does not say how it got them. The ranges are wide.

---

## Part 3. Google Gemini models

For reference. Not usable as crew until a Translator exists.

| Model | Input | Output | Label | Source, date |
|---|---|---|---|---|
| Gemini 4 Neon | $3 | $15 | VETTED, see note | price trackers quoting Google's price list, Nov 23 2026 |
| Gemini 4 Carbon | $2, then $4 from Dec 1 2026 | $10, then $20 from Dec 1 2026 | VETTED, see note | same, and others dated Nov 20 2026 |
| Gemini 4 Argon | $2, then $4 from Dec 1 2026 | $10, then $20 from Dec 1 2026 | VETTED, see note | same |
| Gemini 4 Hydrogen | $1.50 | $7.50 | VETTED, see note | same |
| Gemini 3.8 Flash | $0.75, then $1.50 from Jan 1 2027 | $3.75, then $7.50 from Jan 1 2027 | VETTED, see note | same |

Note: official list prices, read through price-tracking sites. Carbon and Argon double in price on December 1, 2026, two days after this check.

Effort levels and subscription usage for Gemini: **GAP**. Not researched in this version.

---

## What this guide does not have yet

1. How much more usage each effort level costs, for any model.
2. Subscription usage for Sonnet 5.5 and Haiku 5.5.
3. Any measurement of how well each model does each kind of crew work. Part 1's role guidance is judgment.
4. Gemini effort levels and plan limits.
5. OpenAI and Google prices read from the companies' own pages.
6. Models from other companies.

## Sources

- Anthropic pricing: https://platform.claude.com/docs/en/about-claude/pricing
- Claude Code model configuration: https://code.claude.com/docs/en/model-config
- Claude Code subagents: https://code.claude.com/docs/en/sub-agents
- Claude Help Center, Fable on your plan: https://support.claude.com/en/articles/15424964-claude-fable-models-on-your-plan
- MulletIQ, Fable 5.2 usage measurement: https://mulletiq.com/blog/claude-fable-5-2-usage-limits
- Agentpedia, GPT-6 prices and Codex usage: https://agentpedia.codes/blog/gpt-6-astra-vs-sol-vs-luna-pricing-usage
- Nadir, GPT-6 API pricing: https://getnadir.com/blog/gpt-6-sol-luna-pricing-terra-retired-routing/
- Whizi, GPT-6 dates and prices: https://whizi.io/resources/gpt-6/
- AI Ganak, Gemini API pricing: https://aiganak.com/llm-api-pricing/google/
- Maximem, Gemini API pricing: https://www.maximem.ai/blog/gemini-api-pricing-2026
