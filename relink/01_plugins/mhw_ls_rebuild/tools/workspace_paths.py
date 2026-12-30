"""Paths recorded in locally supplied reports must already use the current workspace layout."""
from pathlib import Path

def recorded_path(value):
    return Path(value)
