# apodexis.dev

GitHub Pages serves `docs/` directly, including `CNAME` and `.nojekyll`. The generated HTML, search index and sitemap are checked in. There is no server-side code runner, build action, CDN dependency or analytics script. Serve **only** `docs/` as the root, not the repository.

## Editing and checking

- `base.html` is the common shell. `home.html` is the homepage. Edit `guide.md` for chapters (`# slug | section | title`) and `examples.json` for playground files. A bare `@name` embeds a playground example in the guide. Use fenced `apx` blocks for other complete modules, dependencies before consumers. Chapter and heading slugs are public links.
- `build.py` generates the operation index from the compact reference, protocol catalog and detailed operation notes. The build checks the catalog names against the signatures. It does not change the compiler, MCP resources or native build.
- `docs/site.css`, `guide.css`, `theme.js`, `site.js`, `guide.js`, `play.js` and `demo.mjs` are served as written. The teaching interpreter only implements the sample subset. Keep the limits, avoid evaluating JavaScript from inputs, and check all examples against native execution.

Run from the repository root with Python 3 and Python-Markdown (generated with 3.11.2), Node 22+ and a local native compiler. These tools are for editing or checking the site, not prerequisites for using the compiler.

```sh
python3 tools/site/build.py
python3 tools/site/build.py --check
node tools/site/test.mjs
APX=bin/apodexis python3 tools/site/check_examples.py
python3 -m http.server 0 --bind 127.0.0.1 --directory docs
```

Before publishing, check the printed URL on narrow and desktop screens. Change an example and its input, exercise the failure and reset paths, and follow a search result to its signature. Verify links and benchmark copy against `docs/benchmarks.md`. Include the generated files with the source edits.

## Compact syntax coverage

The first entry in `examples.json` opens by default in both the static HTML
and the playground. Keep the `hello` link in the first-program walkthrough
independent of that order.

The seven editable examples include expression functions, a filtered array
projection, a fold, a guarded integer parse and string aliases. The browser
interpreter does not implement the native toolchain. See the first-program
chapter for its limits. Run the Node checks and native example checks
together. The generator reads aliases from `compiler/apx_vocabulary.h` and
indexes them under canonical built-ins; they do not change the opcode count.

## Assets

The pixel workstation and logo are original site art. The local Latin variable fonts are Space Grotesk and JetBrains Mono from Fontsource, distributed under the accompanying SIL Open Font Licenses in `docs/assets/`.
