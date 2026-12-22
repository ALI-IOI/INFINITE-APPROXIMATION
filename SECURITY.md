# Security

This is a static site. There is no server, no account and no tracking. What a visitor types, saves in the notebook
or answers in practice stays in their browser.

## Report a problem

Please do not open a public issue for a security problem. On GitHub, open the repository's **Security** tab and choose
**Report a vulnerability**. If that button is not there, open an issue that only asks for a private way to talk.
Useful to include: the page, the exact text or link you used, the browser, and what happened.

Only the version on the live site is supported.

## What the code does to stay safe

- **Equations are read by our own parser, never run as code.** An equation has at most 300 characters, an expression
  tree at most 64 levels and 1000 parts. Division by zero and unknown names are refused with a message.
- **A request to the engine** has at most 20,000 characters and 40 fields. The page and the engine both check this.
  The engine runs in a Web Worker that is stopped after 4 seconds.
- **Links are checked.** Every value from the address is limited in length and checked before it is used. A shared problem
  set has at most 20 problems, and an imported notebook file at most 500 kB and 200 entries.
- **Text is shown as text.** Strings from links, files and storage are set with `textContent`.
- **Content security policy:** only this site's own scripts and styles, no inline code, no `eval`, no other hosts
  (`wasm-unsafe-eval` is there only so that the browser may compile the engine). The browser reads the policy from a `<meta>`
  tag, which cannot forbid framing, and `embed.html` is meant to be framed.
- **Third-party code** is KaTeX and three.js, both kept in this repository at a fixed version with their licences.
- **Workflows** may only read the repository, and every action is pinned to a commit.
