// @component third_party-tests
// @purpose   Smoke test pocketfft: FFT kratkeho sinu najde spicku ve spravnem binu.
// @depends   -
#include <doctest.h>

#include <pocketfft_hdronly.h>

#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

TEST_CASE("pocketfft: r2c sinu se 4 periodami v 64 vzorcich") {
    const std::size_t sample_count = 64;
    const std::size_t cycles = 4;  // ocekavana spicka v binu 4
    const double pi = 3.14159265358979323846;

    std::vector<double> signal(sample_count);
    for (std::size_t i = 0; i < sample_count; ++i) {
        signal[i] = std::sin(2.0 * pi * static_cast<double>(cycles * i) / static_cast<double>(sample_count));
    }

    // Realny vstup -> N/2 + 1 komplexnich binu.
    std::vector<std::complex<double>> spectrum(sample_count / 2 + 1);
    const pocketfft::shape_t shape{sample_count};
    const pocketfft::stride_t stride_in{static_cast<std::ptrdiff_t>(sizeof(double))};
    const pocketfft::stride_t stride_out{static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))};
    const std::size_t axis = 0;
    const bool forward = true;
    const double scale = 1.0;
    const std::size_t thread_count = 1;
    pocketfft::r2c(shape, stride_in, stride_out, axis, forward, signal.data(), spectrum.data(), scale, thread_count);

    // Sinus s amplitudou 1 ma v "svem" binu velikost N/2, jinde (skoro) nulu.
    for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
        const double magnitude = std::abs(spectrum[bin]);
        if (bin == cycles) {
            CHECK(magnitude == doctest::Approx(static_cast<double>(sample_count) / 2.0).epsilon(1e-9));
        } else {
            CHECK(magnitude < 1e-9);
        }
    }
}
