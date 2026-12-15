// Most (but not all) enums used in the program.

#ifndef VENTUSGEN_CORE_ENUMS_H
#define VENTUSGEN_CORE_ENUMS_H

namespace ventusgen {
    enum class TurbModel : int
    {
        none = 0, // No turbulence
        ieckai = 1, // IEC Kaimal
        iecvkm = 2, // IEC von Karman
        // gp_llj = 3, // Great Plains Low-Level Jet
        nwtcup = 4, // NWTC (upwind)
        smooth = 5, // Risoe Smooth-Terrain
        wf_upw = 6, // Wind Farm Upwind
        wf_07d = 7, // Wind Farm  7 rotor diameters downwind
        wf_14d = 8, // Wind Farm 14 rotor diameters downwind
        // tidal = 9, // Tidal (Hydro)
        // river = 10, // River (Hydro)
        api = 11, // API
        // modvkm = 12, // user-specified scaling in von Karman model, note: placeholder only, not implemented in original TurbSim
        // usrvkm = 13, // user-specified scaling in von Karman model
        usrinp = 14, // User-defined spectra from file
        // timesr = 15, // time series input from file
#ifdef USE_EXPR
        uexpr = 16, // uniform expression
        hdexpr = 17, // height-dependent expression
#endif
        mann = 18,
    };

    // IEC-family turbulence models: only these read the IEC input keys
    // (IECstandard / IECturbc / IEC_WindType); the other models ignore them.
    constexpr bool is_or_based_on_iec_model(const TurbModel turb_model)
    {
        return turb_model == TurbModel::ieckai || turb_model == TurbModel::iecvkm
            || turb_model == TurbModel::api;
    }

    enum class VentusModel : int {
        uexpr = 0,
        hdexpr = 1,
        mann = 2,
    };

    enum class CohModel : int
    {
        none = 0,
        general = 1,
        iec = 2,
        api = 3,
    };

    enum class IecStandard : int
    {
        std1_ed4 = 0,
        std2_ed3 = 1,
        std3_ed1 = 2,
        std1_ed2 = 3,
        std1_ed3 = 4
    };

    enum class IECWindType : int
    {
        ntm = 0,
        etm = 1,
        ewm = 2,
        ewm1 = 3,
        ewm50 = 4,
    };

    enum class IECVelocityClass : int
    {
        class_1 = 1,
        class_2 = 2,
        class_3 = 3,
    };

    enum class IECTurbClass : int
    {
        c = 0,
        b = 1,
        a = 2,
        a_plus = 3,
    };


    enum class FileFormat : int
    {
        ech = 0,
        bts = 1,   // .bts                           : AeroDyn FF data (binary) [WrADFF]
        wnd = 2,   // .wnd                           : BLADED FF data (binary)  [WrBLFF]
        hh = 3,    // .hh                            : AeroDyn HH data (formatted) [WrADHH]
        bin = 4,   // .bin                           : binary HH turbulence parameters [WrBHHTP]
        dat = 5,   // .dat                           : formatted HH turbulence parameters [WrFHHTP]
        uvw = 6,   // .u, .v, .w                     : formatted FF data (Traditional SNLWIND-3D format) [WrFMTFF]
        // cts = 7,   // .cts                           : coherent turbulence, currently not supported
        twr = 8,   // .twr                           : AeroDyn tower data (binary)
        hawc = 9,  // .hawc, -u.bin, -v.bin, -w.bin  : binary HAWC FF data [WrHAWCFF]
    };

    inline constexpr int n_output_formats = 10;

    enum class ProfileModel: int {
        uniform = 0,
        pl = 1,
        log = 2,
        iec = 3,
        api = 4,
        // jet = 4,
        // h2l = 6,
        usr = 7,
        // ts = 8,
    };

    enum class RngType : int
    {
        ranlux = 0,
        xoshiro256pp = 1,
        // GPU-only backend (cuRAND Philox4_32_10 on the device). A CPU build
        // rejects it during validation.
        philox = 2,
    };

    enum class Major : int {
        col = 0,
        row = 1,
    };

    enum class PointType: int {
        all = 0,
        regular = 1,
        discrete = 2,
        unique_hub = 3,
        tower = 4,
        unique_user = 5,
        // visible/exported subset of the simulated tower points.
        // "tower" includes TurbSim's even-NumGrid_Y hidden point (if enabled);
        // "tower_output" excludes it and is what .bts/.twr writers must use.
        tower_output = 6,
    };

    enum class Method: int {
        cpsd = 0,
        tensor = 1,
    };
}

#endif // VENTUSGEN_CORE_ENUMS_H
