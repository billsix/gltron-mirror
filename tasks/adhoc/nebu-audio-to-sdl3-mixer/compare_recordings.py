#!/usr/bin/env python3
"""Compare two recordings of gltron's sound, numbers only.

Each recording is a raw file SDL's ``disk`` audio driver wrote (signed 16-bit
little-endian, stereo, 44100 Hz). The same scene played twice never lines up
sample for sample (the game's frame timing differs run to run), so the
comparison is of measures that do not depend on alignment:

- the length and the overall RMS level of each channel;
- the left/right balance (left RMS over right RMS);
- the spread of the level over time (the RMS of each half second);
- how alike the two spectra are: the correlation of their log-magnitude
  spectra, averaged over one-second windows and binned to 100 bands
  between 50 Hz and 10 kHz, plus each one's spectral centroid;
- the number of clipped samples (at the 16-bit limits).

Usage::

    python3 compare_recordings.py OLD.raw NEW.raw [START_SECONDS LENGTH_SECONDS]
"""

import sys

import numpy as np
import numpy.typing as npt

RATE: int = 44100
BANDS: int = 100


def load(path: str, start: float, length: float) -> npt.NDArray[np.float64]:
    """Read a raw recording as frames of (left, right) floats.

    Args:
        path: the raw file.
        start: seconds to skip.
        length: seconds to keep (0 keeps the rest).

    Returns:
        npt.NDArray[np.float64]: an (n, 2) array of samples.
    """
    samples: npt.NDArray[np.float64] = (
        np.fromfile(path, dtype="<i2").reshape(-1, 2).astype(np.float64)
    )
    first: int = int(start * RATE)
    last: int = first + int(length * RATE) if length > 0 else len(samples)
    return samples[first:last]


def band_spectrum(samples: npt.NDArray[np.float64]) -> npt.NDArray[np.float64]:
    """The mean log-magnitude spectrum of the mono mix, in log-spaced bands.

    Args:
        samples: an (n, 2) array of samples.

    Returns:
        npt.NDArray[np.float64]: BANDS values, in decibels.
    """
    mono: npt.NDArray[np.float64] = samples.mean(axis=1)
    edges: npt.NDArray[np.float64] = np.geomspace(50.0, 10000.0, BANDS + 1)
    frequencies: npt.NDArray[np.float64] = np.fft.rfftfreq(RATE, 1.0 / RATE)
    windows: list[npt.NDArray[np.float64]] = [
        np.abs(np.fft.rfft(mono[i : i + RATE] * np.hanning(RATE)))
        for i in range(0, len(mono) - RATE + 1, RATE)
    ]
    magnitude: npt.NDArray[np.float64] = np.mean(windows, axis=0)
    bands: npt.NDArray[np.float64] = np.array(
        [
            magnitude[(frequencies >= low) & (frequencies < high)].mean()
            for low, high in zip(edges[:-1], edges[1:], strict=True)
        ],
    )
    return 20.0 * np.log10(bands + 1e-9)


def centroid(samples: npt.NDArray[np.float64]) -> float:
    """The spectral centroid of the mono mix, in hertz.

    Args:
        samples: an (n, 2) array of samples.

    Returns:
        float: the magnitude-weighted mean frequency.
    """
    magnitude: npt.NDArray[np.float64] = np.abs(np.fft.rfft(samples.mean(axis=1)))
    frequencies: npt.NDArray[np.float64] = np.fft.rfftfreq(len(samples), 1.0 / RATE)
    return float((magnitude * frequencies).sum() / magnitude.sum())


def describe(label: str, samples: npt.NDArray[np.float64]) -> None:
    """Print one recording's measures.

    Args:
        label: a name for the line.
        samples: an (n, 2) array of samples.
    """
    rms: npt.NDArray[np.float64] = np.sqrt((samples**2).mean(axis=0))
    half: int = RATE // 2
    envelope: list[float] = [
        float(np.sqrt((samples[i : i + half] ** 2).mean()))
        for i in range(0, len(samples) - half + 1, half)
    ]
    clipped: int = int((np.abs(samples) >= 32767).sum())
    print(
        f"{label}: {len(samples) / RATE:.2f} s, RMS L {rms[0]:.0f} R {rms[1]:.0f}, "
        f"L/R {rms[0] / rms[1]:.3f}, half-second RMS min {min(envelope):.0f} "
        f"median {float(np.median(envelope)):.0f} max {max(envelope):.0f}, "
        f"centroid {centroid(samples):.0f} Hz, clipped samples {clipped}",
    )


def main(argv: list[str]) -> int:
    """Load both recordings and print the comparison.

    Args:
        argv: OLD NEW [START LENGTH].

    Returns:
        int: 0.
    """
    start: float = float(argv[2]) if len(argv) > 2 else 0.0
    length: float = float(argv[3]) if len(argv) > 3 else 0.0
    old: npt.NDArray[np.float64] = load(argv[0], start, length)
    new: npt.NDArray[np.float64] = load(argv[1], start, length)
    describe("old", old)
    describe("new", new)
    correlation: float = float(
        np.corrcoef(band_spectrum(old), band_spectrum(new))[0, 1]
    )
    print(f"spectrum correlation (100 bands, 50 Hz-10 kHz): {correlation:.3f}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
