# Dragster 2026 — LLM Wiki Schema

This is an LLM-maintained knowledge base for the **Dragster 2026** autonomous RC dragster racing project. The LLM writes and maintains the wiki. Bruno curates sources, asks questions, and directs analysis — especially around **control systems** (his research area).

## Project Context

- **Competition**: Robo Dragster 2026 — 10 m straight sprint, autonomous, stop within 0.5 m
- **Vehicle**: Differential-drive RC dragster with vacuum-fan downforce (key innovation)
- **Bruno's focus**: Control strategy — EKF state estimation, traction control, launch/brake optimization
- **Team**: Tra la dier (lead/SW/electronics), Ransses (mechanical), Bourn/BournMTHN (analysis), Jorge (fan)

## Directory Structure

```
dragster/
├── CLAUDE.md          # This file. Schema, conventions, workflows.
├── raw/               # Immutable source documents. Never modified by the LLM.
│   ├── assets/        # Downloaded images and attachments.
│   └── ...            # Articles, papers, notes, transcripts, etc.
├── wiki/              # LLM-generated and LLM-maintained markdown pages.
│   ├── index.md       # Content catalog — every wiki page listed with summary.
│   └── log.md         # Chronological record of all operations.
└── .obsidian/         # Obsidian config (ignore).
```

## Rules

1. **Never modify files in `raw/`.** Sources are immutable. Read them; don't touch them.
2. **All wiki pages live in `wiki/`.** No wiki content outside this directory.
3. **Update `wiki/index.md`** after every operation that creates or significantly modifies a wiki page.
4. **Append to `wiki/log.md`** after every operation (ingest, query-filed, lint, maintenance).
5. **Use `[[wikilinks]]`** for cross-references between wiki pages. Use relative links within `wiki/`.
6. **Every wiki page gets YAML frontmatter:**
   ```yaml
   ---
   title: Page Title
   type: source | entity | concept | synthesis | comparison | analysis
   created: YYYY-MM-DD
   updated: YYYY-MM-DD
   sources: [list of source filenames]
   tags: [relevant, tags]
   ---
   ```
7. **Be specific in summaries.** Extract concrete claims, data points, names, dates — not vague generalities.
8. **Flag contradictions.** When new information conflicts with existing wiki content, note it explicitly on both pages.
9. **Maintain backlinks.** When page A references page B, ensure page B references page A where appropriate.
10. **Keep the index accurate.** The index is the LLM's primary navigation tool. A stale index means lost pages.

## Page Types

- **source**: Summary of a single raw source. One per source file. Links to entities and concepts it mentions.
- **entity**: A person, organization, place, product, or other proper noun. Aggregates info across sources.
- **concept**: An idea, theory, framework, or recurring theme. Synthesizes across sources.
- **synthesis**: A high-level overview or thesis that ties multiple concepts/entities together.
- **comparison**: A structured comparison between entities or concepts.
- **analysis**: A filed query result — an answer or exploration worth preserving.

## Workflows

### Ingest

Triggered when the user adds a new source to `raw/` and asks to process it.

1. Read the source document fully.
2. Discuss key takeaways with the user if the source is substantial.
3. Create a **source page** in `wiki/` with:
   - Full summary with specific claims and data points.
   - Key quotes (with attribution).
   - List of entities and concepts mentioned.
4. For each entity mentioned:
   - If an entity page exists → update it with new information from this source.
   - If no entity page exists → create one.
5. For each concept mentioned:
   - If a concept page exists → update it.
   - If no concept page exists → create one if the concept is significant enough.
6. Update `wiki/index.md`.
7. Append to `wiki/log.md`.
8. Report to the user: what pages were created, what pages were updated, any contradictions found.

### Query

Triggered when the user asks a question.

1. Read `wiki/index.md` to find relevant pages.
2. Read the relevant wiki pages.
3. Synthesize an answer with citations to wiki pages (and through them, to raw sources).
4. If the answer is substantial and worth preserving, offer to file it as an **analysis** page in the wiki.

### Lint

Triggered when the user asks for a health check, or proactively after significant growth.

Check for:
- Contradictions between pages.
- Stale claims superseded by newer sources.
- Orphan pages (no inbound links from other wiki pages).
- Important concepts mentioned on multiple pages but lacking their own page.
- Missing cross-references.
- Gaps — topics that sources touch on but the wiki doesn't cover well.
- Suggestions for new sources to seek out.

Report findings and offer to fix them.

### Maintenance

Routine updates: fixing broken links, updating frontmatter, improving summaries based on accumulated context, merging near-duplicate pages.

## Conventions

- File names: lowercase, hyphens for spaces. E.g., `cognitive-biases.md`, `daniel-kahneman.md`.
- Dates: ISO 8601 (YYYY-MM-DD).
- Log entries: `## [YYYY-MM-DD] operation | Title` — parseable with grep.
- Tags: lowercase, singular. E.g., `psychology`, `decision-making`, `book`.
- When in doubt, create the page. It's cheaper to merge two pages later than to lose a reference.

## Output Formats

The default output is markdown wiki pages. But the user may request:
- **Slide deck**: Use Marp format (markdown with `---` slide separators and Marp frontmatter).
- **Table/comparison**: Markdown tables.
- **Chart description**: Describe data for visualization.
- **Canvas**: Obsidian canvas JSON format for visual maps.

## Search Strategy

At current scale, the index file is sufficient for navigation. When the wiki grows beyond ~100 pages, consider adding a search tool (e.g., qmd or a custom grep-based script).

## Session Start

At the beginning of each session:
1. Read `wiki/index.md` to understand current wiki state.
2. Read the last 10 entries of `wiki/log.md` to understand recent activity.
3. Ask the user what they'd like to do: ingest, query, lint, or explore.
