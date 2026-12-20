# Security policy

## Supported versions

We provide security fixes for the latest tagged release of CCMath.

## Reporting

Please email me at ianpike98cs(at)gmail(dot)com with any security questions or reports.
If you've found a vulnerability, let us know who it affects and how we can reproduce it.
Please keep the report private until a fix is available.

We aim to acknowledge your report within 14 days.
Once we've confirmed the issue, we'll assess its severity and let you know when to expect a fix.
We'll include any necessary fixes in the next release.

Unless you'd prefer to remain anonymous, we'll also credit you in the security advisory.

## Using CCMath with untrusted input

Use the same CCMath options and target instruction set in every translation unit so that inline definitions agree.
The library makes no constant-time guarantee.

- Pass valid, writable output pointers to frexp, modf and remquo.
- Before taking an integer absolute value, check that the magnitude fits in the result type.
- Check [alignment and division results](include/ccmath/ext/README.md) before using them as sizes.
