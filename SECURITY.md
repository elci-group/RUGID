# Security policy

## Reporting a problem

Please report it privately: on the repository's **Security** tab, choose
**Report a vulnerability**. Do not open a public issue.

Include the input that triggers it, what happened, and the commit you used.

## What counts

RUGID reads files that may come from someone else. These are security problems:

- A scene, STL or RGD file that crashes, hangs or exhausts memory.
- A scene that puts script, or a link that loads by itself, into the SVG output.
- Memory unsafety anywhere.

A program that builds `SvgNode::RawSvg` from untrusted text is outside this
policy: that node is documented as unescaped.

## Supported versions

RUGID has no releases yet. Fixes are made on `master`.
