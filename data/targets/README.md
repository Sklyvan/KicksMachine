# Style targets

Committed per-style statistics written by `kicklab targets` (`<style>.json`, one per style id of
`tools/config/style_keywords.yaml`), anonymised: they hold measured ranges and anonymised reference
ids only, never paths, pack or file names, or audio (CLAUDE.md rules 1 to 3). The JSON Schema is
`tools/kicklab/targets_schema.py`; `tools/kicklab/tests/test_acc_targets.py` validates every file.

## Three kinds of file

| kind | `no_samples` | `reason` | content |
|---|---|---|---|
| measured | `false` | absent | weighted median, IQR, 5th to 95th percentile, `n`, `weighted_n` per feature, curves, 5 medoid ids, outlier ids |
| brief-only stub | `true` | `brief_only` | `schema_version`, `style`, `family`, `no_samples`, `reason`, `hypothesis_id`, `hypothesis`, `source`, optional `notes`; no statistics |
| derived stub | `true` | `derived` | the stub keys plus `derived_from` and the derived (not measured) statistics, scaled from a measured style |

A style without full kicks has no measured samples, so it is a stub. A derived style (speedcore,
terrorcore, industrial hardcore) is a stub too: its numbers are scaled or blended from measured styles
and are a starting point for presets, never a loss target. `hypothesis_id` is the style id in
`tools/config/style_hypotheses.yaml`.

## Reading targets

Use `kicklab.targets_io`, never raw `json.load`, wherever a target counts as measured data (the
fitter's loss validator, render-versus-target checks):

```python
from kicklab.targets_io import NoSamplesError, TargetSchemaError, load_target

doc = load_target("data/targets/zaag.json")              # measured: returned
doc = load_target("data/targets/screech.json")           # stub: raises NoSamplesError
doc = load_target("data/targets/screech.json", allow_no_samples=True)  # describing tools only
```

`load_target` validates every file that declares a `schema_version` against the JSON Schema first
and raises `TargetSchemaError` for a malformed one, stub or not (the message gives the style and the
number of errors, the `errors` attribute lists them). A schema version other than the current one is
malformed: regenerate the file with `kicklab targets`. A JSON object without `schema_version` cannot
be validated; it counts as measured unless it carries `no_samples: true` or a `samples` or `files`
count of zero, which raise `NoSamplesError`.
