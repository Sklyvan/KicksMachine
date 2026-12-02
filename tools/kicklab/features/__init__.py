"""Per-file feature extractors for ``kicklab analyze`` (BRIEF 5 items 1 to 9).

Every extractor takes 48 kHz float arrays and returns plain dicts of scalars or small arrays,
so results can be cached in parquet and aggregated by ``kicklab targets``.
"""
