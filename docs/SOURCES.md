# Published basis

Septima is an original implementation and combination of published methods. Its tail, decay filters, EQ and ducker come from [Skyloom](https://github.com/chmaha/skyloom), by the same author. This page lists what each part rests on.

| Part | Source |
|---|---|
| Artificial reverberation, echo density | M. R. Schroeder, "Natural Sounding Artificial Reverberation", J. Audio Eng. Soc. 10(3), 219-223, 1962 |
| Orthogonal-matrix feedback networks | M. A. Gerzon, "Synthetic Stereo Reverberation", Studio Sound 13, 632-635, 1971, and 14, 24-28, 1972 |
| Multichannel feedback delay networks | J. Stautner, M. Puckette, "Designing Multi-Channel Reverberators", Computer Music Journal 6(1), 52-65, 1982 |
| Absorption matched to each delay, so that all lines share one decay curve | J.-M. Jot, A. Chaigne, "Digital Delay Networks for Designing Artificial Reverberators", AES 90th Convention, preprint 3030, 1991 |
| Early reflections as a tapped delay | J. A. Moorer, "About This Reverberation Business", Computer Music Journal 3(2), 1979 |
| Scattering: short delays between lossless mixers | S. J. Schlecht, E. A. P. Habets, "Scattering in Feedback Delay Networks", IEEE/ACM TASLP 28, 1915-1924, 2020, doi:10.1109/TASLP.2020.3001395 |
| Modulation: a lossless mixing matrix that changes slowly | S. J. Schlecht, E. A. P. Habets, "Time-varying feedback matrices in feedback delay networks and their application in artificial reverberation", JASA 138(3), 1389-1398, 2015, doi:10.1121/1.4928394 |
| Decay filters fitted as an equaliser | V. Välimäki, K. Prawda, S. J. Schlecht, "Two-Stage Attenuation Filter for Artificial Reverberation", IEEE Signal Processing Letters 31, 391-395, 2024 |
| Peak, shelf and lowpass filter formulas | R. Bristow-Johnson, "Audio EQ Cookbook", W3C Working Group Note, 8 June 2021 |
| EQ: analogue-matched filters without the usual squeeze near the top | M. Vicanek, "Matched Second Order Digital Filters", 14 February 2016, https://www.vicanek.de/articles/BiquadFits.pdf |
| Echo density measurement, for the figures on the website | J. S. Abel, P. Huang, "A Simple, Robust Measure of Reverberation Echo Density", AES 121st Convention, paper 6985, 2006 |
| Random numbers for delays, signs and patterns | G. L. Steele, D. Lea, C. H. Flood, "Fast Splittable Pseudorandom Number Generators", OOPSLA 2014; constants as in S. Vigna's public domain splitmix64 |

Not from a publication: the rules that turn the knobs into sound, the early reflection patterns and the shape of NonLin, which were fitted to measurements of the Bricasti M7; the combination of the parts; and the surround modes.
