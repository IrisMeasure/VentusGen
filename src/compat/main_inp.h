// Convert the main .inp file (as string) of TurbSim 2.0 to a .toml format
// Also insert the new key-value pairs to the .toml format

#ifndef VENTUSGEN_COMPAT_MAIN_INP_H
#define VENTUSGEN_COMPAT_MAIN_INP_H

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>
#include <fmt/format.h>

#include "support_structs.h"
#include "compat_utils.h"

#include "../io/input/input_parameters.h"
#include "../core/app_metrics.h"
#include "../core/constants.h"
#include "../core/utils.h"

namespace ventusgen::compat {

    inline void write_ventus_options(std::string &toml)
    {
        const VentusOptions ventus{};
        toml += fmt::format("[\"{}\"]{}", VentusOptions::title, newline);
        // Every key below is optional, so its value comes from the struct default in
        // input_parameters.h rather than from the .inp file: the default is written
        // down exactly once, and this template only supplies the comment.
        add_defaulted_to_toml(ventus.noise_mode,
                              "Noise construction of the CPSD (spectral) models. "
                              "\"TurbSim\" = unit-modulus random phases in TurbSim's sample order, which is bit-compatible with TurbSim when the RNG and the seed match; "
                              "\"ExactGaussian\" = exact complex-Gaussian noise. Ignored by the Mann tensor model.", toml);
        add_defaulted_to_toml(ventus.parallelism,
                              "For CPU, this means the number of threads; for CUDA, this means the number of streams. "
                              "Set to 0 for auto-detection (for CPU, uses all logical cores; for CUDA, uses 4 streams)", toml);
        add_defaulted_to_toml(ventus.extended_method,
                              "Coherence-matrix factorization: \"none\" = dense Cholesky (the default and the "
                              "previous behaviour), \"SparseLLT\" = sparse Cholesky for large grids. CPU only: a CUDA build "
                              "always uses cuSolverDn and warns when this key is \"SparseLLT\".", toml);
        add_defaulted_to_toml(ventus.sparse_tol,
                              "Sparse factorization only: entries with abs(coherence) <= SparseTol are dropped. "
                              "0 keeps only the hard zeros and reproduces the dense path bit for bit.", toml);
        add_defaulted_to_toml(ventus.sparse_density,
                              "Sparse factorization is taken only when the lower-triangle density is below this value; "
                              "inert below 256 grid points.", toml);
        add_defaulted_to_toml(ventus.schema_version,
                              fmt::format("Input-schema version of this deck. This build accepts 1..{}; "
                                          "a larger value needs a newer VentusGen.", input_schema_version),
                              toml);
        toml += newline;
    }

    inline void write_mann_parameters(std::string &toml)
    {
        const MannParameters mann{};
        toml += fmt::format("[\"{}\"]{}", MannParameters::title, newline);
        toml += "# Mann model parameters.\n"
                "\n"
                "# nx equals the number of time steps of the CPSD-based models; ny and nz equal\n"
                "# NumGrid_Y and NumGrid_Z.  Aperiodic_X/Y/Z double the corresponding dimension;\n"
                "# doubling in y and z removes periodic artifacts, otherwise the two ends of the\n"
                "# field would be identical.\n"
                "\n";

        add_scalar_to_toml(mann.ae, "0.156   Spectral scaling factor (αε^{2/3})", toml);
        add_scalar_to_toml(mann.l_scale, "33.6  For the IEC Mann model this is 0.8 * min(42.0, 0.7 * HubHt), i.e. 33.6 for HubHt >= 60 m", toml);
        add_scalar_to_toml(mann.gamma, "3.9  For the IEC Mann model this is 3.9", toml);
        // Optional keys: the values come from the struct defaults in
        // input_parameters.h, so a converted deck and a deck that omits the keys behave
        // the same way (Y/Z doubling is on: it removes the periodic artifacts).
        add_defaulted_to_toml(mann.sinc_thres, "Threshold for the Mann sinc correction at low frequencies", toml);
        add_defaulted_to_toml(mann.aperiodic_x, "Doubles the number of grid points in x", toml);
        add_defaulted_to_toml(mann.aperiodic_y, "Doubles the number of grid points in y (removes periodic artifacts)", toml);
        add_defaulted_to_toml(mann.aperiodic_z, "Doubles the number of grid points in z (removes periodic artifacts)", toml);

    }

    inline std::string convert_main_inp_to_toml(const std::vector<std::string>& lines)
    {
        std::string toml{};
        toml.reserve(8192);
        toml += fmt::format("# {} v{} .toml file{}", AppMetrics::app_name, AppMetrics::app_version, newline);
        toml += fmt::format("# Automatically generated from the TurbSim .inp file{}", newline);
        toml += fmt::format(
            "# Comments are inherited from that .inp file; options VentusGen does not implement are kept{}"
            "# as comments, and comments rewritten for VentusGen are followed by a \"TurbSim original:\" line.{}"
            "# Current input reference: VentusGen.toml.{}",
            newline, newline, newline);
        toml += newline;

        const Runtime rt{};
        toml += fmt::format("[\"{}\"]{}", Runtime::title, newline);
        // The "TurbSim v2" .inp format drifted without a version bump: newer files
        // ("v2 (OpenFAST)") carry WrHAWCFF on line 12 and no Clockwise, older ones
        // carry WrFMTFF there plus a Clockwise line. Locate the runtime entries by
        // the key name embedded in each line instead of by fixed position.
        const auto find_line = [&](const std::string_view key, const std::size_t first,
                                   const std::size_t last) -> const std::string * {
            for (std::size_t i = first; i <= last && i < lines.size(); ++i) {
                if (lines[i].find(key) != std::string::npos) { return &lines[i]; }
            }
            return nullptr;
        };
        const auto runtime_line = [&](const std::string_view key) { return find_line(key, 3, 17); };

        // add_scalar_to_toml(rt.echo, lines[3], toml);
        if (const auto *line = runtime_line("RandSeed1")) {
            add_scalar_with_original(rt.rand_seed, *line, "Random seed (-2^63 to 2^63 - 1)", toml);
        }
        if (const auto *line = runtime_line("RandSeed2")) {
            add_scalar_with_original(rt.prng, *line, "pRNG: \"RANLUX\" or \"XOSHIRO256PP\" (\"PHILOX\" in CUDA builds only)", toml);
        }
        if (const auto *line = runtime_line("WrBHHTP")) { add_scalar_to_toml(rt.wr_bhhtp, *line, toml); }
        if (const auto *line = runtime_line("WrFHHTP")) { add_scalar_to_toml(rt.wr_fhhtp, *line, toml); }
        if (const auto *line = runtime_line("WrADHH")) { add_scalar_to_toml(rt.wr_adhh, *line, toml); }
        if (const auto *line = runtime_line("WrADFF")) { add_scalar_to_toml(rt.wr_adff, *line, toml); }
        if (const auto *line = runtime_line("WrBLFF")) { add_scalar_to_toml(rt.wr_blff, *line, toml); }
        if (const auto *line = runtime_line("WrADTWR")) { add_scalar_to_toml(rt.wr_adtwr, *line, toml); }
        if (const auto *line = runtime_line("WrHAWCFF")) {
            add_scalar_to_toml(rt.wr_hawcff, *line, toml);
        } else {
            // Not present in old .inp files; the equivalent TurbSim flag was
            // WrFMTFF, which VentusGen maps to its own flag below.
            add_scalar_to_toml(rt.wr_hawcff,
                               "False   Output full-field time-series data in HAWC form? (Generates RootName.hawc)",
                               toml);
        }
        if (const auto *line = runtime_line("WrFMTFF")) { add_scalar_to_toml(rt.wr_fmtff, *line, toml); }
        if (const auto *line = runtime_line("WrACT")) {
            add_scalar_with_original(rt.wr_act, *line,
                                     "coherent turbulence time steps are not supported in VentusGen (.cts is never "
                                     "written); keep false",
                                     toml);
        }
        if (const auto *line = runtime_line("Clockwise")) { add_commented_original("Clockwise", *line, toml); }
        if (const auto *line = runtime_line("ScaleIEC")) { add_scalar_to_toml(rt.scale_iec, *line, toml); }
        toml += newline;

        const TurbineSpec turbine{};
        toml += fmt::format("[\"{}\"]{}", TurbineSpec::title, newline);
        add_scalar_to_toml(turbine.num_grid_z, lines[18], toml);
        add_scalar_to_toml(turbine.num_grid_y, lines[19], toml);
        add_scalar_to_toml(turbine.time_step, lines[20], toml);
        add_scalar_to_toml(turbine.analysis_time, lines[21], toml);
        add_scalar_to_toml(turbine.usable_time, lines[22], toml);
        add_scalar_to_toml(turbine.hub_ht, lines[23], toml);
        add_scalar_to_toml(turbine.grid_height, lines[24], toml);
        add_scalar_to_toml(turbine.grid_width, lines[25], toml);
        add_scalar_to_toml(turbine.v_flow_ang, lines[26], toml);
        add_scalar_to_toml(turbine.h_flow_ang, lines[27], toml);
        toml += newline;

        const Met met{};
        toml += fmt::format("[\"{}\"]{}", Met::title, newline);

        add_scalar_with_original(
            met.turb_model, lines[30],
            "Turbulence model (\"IECKAI\", \"IECVKM\", \"NWTCUP\", \"SMOOTH\", \"WF_UPW\", \"WF_07D\", \"WF_14D\", "
            "\"API\", \"USRINP\", \"NONE\"; \"MANN\" is experimental)",
            toml);
        if (const auto turb_model_upper = utils::to_upper_copy(utils::trim_chars(extract_scalar(lines[30]).value, "\""));
            turb_model_upper == "USRINP") {
            auto [value, comment] = extract_scalar(lines[31]);
            std::filesystem::path turb_model_path = utils::trim_chars(std::move(value), " \t\n\r\"'");
            turb_model_path.replace_extension(".csv");
            toml += fmt::format("{} = \"{}\" # {}{}", met.user_file.first, turb_model_path.string(), comment, newline);
        }
        else {
            add_scalar_with_original(met.user_file, lines[31],
                                     "user-defined spectrum file (only read for TurbModel = \"USRINP\")", toml);
        }

        add_scalar_to_toml(met.iec_standard, lines[32], toml);
        add_scalar_with_original(met.iec_turb_c, lines[33],
                                 "IEC turbulence characteristic (\"A+\", \"A\", \"B\", \"C\" or the turbulence "
                                 "intensity in percent)",
                                 toml);
        add_scalar_to_toml(met.iec_wind_type, lines[34], toml);
        add_scalar_to_toml(met.etm_c, lines[35], toml);
        add_scalar_with_original(met.wind_profile_type, lines[36],
                                 "Velocity profile (\"UNIFORM\", \"LOG\", \"PL\", \"API\", \"USR\", \"IEC\")", toml);

        if (const auto profile_upper = utils::to_upper_copy(utils::trim_chars(extract_scalar(lines[36]).value, "\""));
            profile_upper == "USR") {
            auto [value, comment] = extract_scalar(lines[37]);
            std::filesystem::path profile_path = utils::trim_chars(std::move(value), " \t\n\r\"'");
            profile_path.replace_extension(".csv");
            toml += fmt::format("{} = \"{}\" # {}{}", met.profile_file.first, profile_path.string(), comment, newline);
        }
        else {
            add_scalar_with_original(met.profile_file, lines[37],
                                     "user-defined profile file (WindProfileType = \"USR\" only)", toml);
        }

        add_scalar_to_toml(met.ref_ht, lines[38], toml);
        add_scalar_with_original(met.u_ref, lines[39], "Mean (total) velocity at the reference height [m/s]", toml);
        add_scalar_to_toml(met.pl_exp, lines[41], toml);
        add_scalar_to_toml(met.z0, lines[42], toml);
        toml += newline;

        const NonIecMet non_iec_met{};
        toml += fmt::format("[\"{}\"]{}", NonIecMet::title, newline);
        add_scalar_to_toml(non_iec_met.latitude, lines[45], toml);
        add_scalar_to_toml(non_iec_met.rich_no, lines[46], toml);
        add_scalar_to_toml(non_iec_met.u_star, lines[47], toml);
        add_scalar_to_toml(non_iec_met.zi, lines[48], toml);
        add_scalar_to_toml(non_iec_met.pc_uw, lines[49], toml);
        add_scalar_to_toml(non_iec_met.pc_uv, lines[50], toml);
        add_scalar_to_toml(non_iec_met.pc_vw, lines[51], toml);
        toml += newline;

        const SpatialCoherence coh{};
        toml += fmt::format("[\"{}\"]{}", SpatialCoherence::title, newline);
        add_scalar_to_toml(coh.sc_mod1, lines[54], toml);
        add_scalar_to_toml(coh.sc_mod2, lines[55], toml);
        add_scalar_to_toml(coh.sc_mod3, lines[56], toml);
        add_2d_array_to_toml(coh.inc_dec1, lines[57], toml,
                             "u-component coherence parameters [-, m^-1] (e.g. [42.0, 0.42]) (or \"default\")");
        add_2d_array_to_toml(coh.inc_dec2, lines[58], toml,
                             "v-component coherence parameters [-, m^-1] (e.g. [42.0, 0.42]) (or \"default\")");
        add_2d_array_to_toml(coh.inc_dec3, lines[59], toml,
                             "w-component coherence parameters [-, m^-1] (e.g. [42.0, 0.42]) (or \"default\")");
        add_scalar_to_toml(coh.coh_exp, lines[60], toml);
        toml += newline;

        return toml;
    }
}

#endif // VENTUSGEN_COMPAT_MAIN_INP_H
