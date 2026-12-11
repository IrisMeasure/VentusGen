// `OutputManager` manages simulation output file I/O. Supports multiple formats,
// uses temp files + atomic rename for safety, and aggregates write statuses.

#include "output_manager.h"

#include "aerodyn_hh.h"
#include "bladed_wnd.h"
#include "formatted_uvw.h"
#include "hawc.h"
#include "hub_turb.h"
#include "separate_twr.h"
#include "turbsim_bts.h"
#include "../../core/utils.h"

namespace ventusgen::io {
    using namespace ventusgen::utils;
    namespace fs = std::filesystem;

    Result<OutputManager> OutputManager::init(const InputParameters& params, const fs::path& input_path)
    {
        OutputManager out_mgr {};
        auto requirements = build_requirements(params, input_path);
        std::array<std::vector<PathHandler>, static_cast<size_t>(n_output_formats)> temp_handlers{};
        for (const auto& [type, filename, behavior] : requirements) {
            auto path_handler_res = PathHandler::create(filename, behavior);
            out_mgr.init_reporter.add(path_handler_res.result());
            if (path_handler_res) {
                const auto idx = static_cast<size_t>(type);
                temp_handlers[idx].emplace_back(std::move(*path_handler_res));
            }
        }
        if (out_mgr.init_reporter.has_fatal()) {
            return Result<OutputManager>::error(out_mgr.init_reporter.get_message());
        }
        out_mgr.active_handlers_ = std::move(temp_handlers);
        return Result<OutputManager>::success(std::move(out_mgr));
    }

    bool OutputManager::has_file(const FileFormat type) const
    {
        const auto idx = static_cast<size_t>(type);
        if (idx >= static_cast<size_t>(n_output_formats)) return false;
        return !active_handlers_[idx].empty();
    }

    void OutputManager::write_formats(std::initializer_list<std::pair<FileFormat, WriterFnPtr>> entries, const OutputContext& ctx) const {
        for (const auto& [fmt, writer] : entries) {
            auto res = make_bundle(active_handlers_[static_cast<int>(fmt)]);
            output_reporter += res.status();
            if (res) {
                auto bundle = std::move(res).unwrap();
                output_reporter += write_safely(writer, bundle, ctx);
            }
        }
    }

    void OutputManager::write_before_affine(const OutputContext& ctx) const {
        write_formats({
            { FileFormat::hh,  write_aerodyn_hh  },
            { FileFormat::bin, write_hub_turb_bin },
            { FileFormat::dat, write_hub_turb_dat },
        }, ctx);
    }

    void OutputManager::write(const OutputContext& ctx) const {
        write_formats({
            { FileFormat::bts,  write_turbsim_bts   },
            { FileFormat::wnd,  write_bladed_wnd    },
            { FileFormat::uvw,  write_formatted_uvw },
            { FileFormat::twr,  write_separate_twr  }, // todo: remove seperate .twr support
            { FileFormat::hawc, write_hawc2        },
        }, ctx);
    }

    Result<fs::path> OutputManager::get_target_path(const FileFormat type, const size_t idx) const
    {
        const auto format_idx = static_cast<size_t>(type);
        if (format_idx >= static_cast<size_t>(n_output_formats) || active_handlers_[format_idx].empty()) {
            return Result<fs::path>::error("Requested path for an unprepared file format!");
        }
        return Result<fs::path>::success(active_handlers_[format_idx][idx].target_path());
    }

    std::vector<OutputManager::OutputRequirement> OutputManager::build_requirements(
        const InputParameters& inputs, const fs::path& input_path)
    {
        std::vector<OutputRequirement> reqs;

        const auto& ro = inputs.runtime_options;
        // if (as_bool(ro.echo)) { reqs.push_back({
        //         FileFormat::ech,
        //         fs::path(input_path).replace_extension(".ech")
        //     });}

        if (as_bool(ro.wr_bhhtp)) {
            reqs.push_back({
                FileFormat::bin,
                fs::path(input_path).replace_extension(".bin")
            });
        }

        if (as_bool(ro.wr_fhhtp)) {
            reqs.push_back({
                FileFormat::dat,
                fs::path(input_path).replace_extension(".dat")
            });
        }

        if (as_bool(ro.wr_adhh)) {
            reqs.push_back({
                FileFormat::hh,
                fs::path(input_path).replace_extension(".hh")
            });
        }

        if (as_bool(ro.wr_adff)) {
            reqs.push_back({
                FileFormat::bts,
                fs::path(input_path).replace_extension(".bts")
            });
        }

        if (as_bool(ro.wr_blff)) {
            reqs.push_back({
                FileFormat::wnd,
                fs::path(input_path).replace_extension(".wnd")
            });
        }

        if (as_bool(ro.wr_adtwr)) {
            if (!as_bool(ro.wr_adff) && !as_bool(ro.wr_blff)) {
                reqs.push_back({
                    FileFormat::bts,
                    fs::path(input_path).replace_extension(".bts")
                });
            }
            else if (as_bool(ro.wr_blff)) {
                reqs.push_back({
                    FileFormat::twr,
                    fs::path(input_path).replace_extension(".twr")
                });
            }
        }

        if (as_bool(ro.wr_fmtff)) {
            reqs.push_back({
                FileFormat::uvw,
                fs::path(input_path).replace_extension(".u")
            });
            reqs.push_back({
                FileFormat::uvw,
                fs::path(input_path).replace_extension(".v")
            });
            reqs.push_back({
                FileFormat::uvw,
                fs::path(input_path).replace_extension(".w")
            });
        }

        if (as_bool(ro.wr_hawcff)) {
            const auto parent = input_path.parent_path();
            const auto stem = input_path.stem();
            const auto u_bin = parent / fmt::format("{}-u.bin", stem.string());
            const auto v_bin = parent / fmt::format("{}-v.bin", stem.string());
            const auto w_bin = parent / fmt::format("{}-w.bin", stem.string());
            const auto hawc = parent / fmt::format("{}.hawc", stem.string());
            reqs.push_back({FileFormat::hawc, u_bin});
            reqs.push_back({FileFormat::hawc, v_bin});
            reqs.push_back({FileFormat::hawc, w_bin});
            reqs.push_back({FileFormat::hawc, hawc});
        }

        return reqs;
    }

    fs::path OutputManager::generate_temp_filepath(const fs::path& target_path) noexcept
    {
        auto now = std::chrono::system_clock::now();
        auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();

#ifdef _WIN32
        uint64_t pid = _getpid();
#else
        uint64_t pid = getpid();
#endif
        static std::atomic<uint64_t> seq{0};
        uint64_t pseudo_random = static_cast<uint64_t>(nanos) ^ (pid << 16) ^ (seq.fetch_add(1) << 8);;
        std::time_t now_c = std::chrono::system_clock::to_time_t(now);
        std::tm tm_buf{};
#ifdef _WIN32
        localtime_s(&tm_buf, &now_c);
#else
        localtime_r(&now_c, &tm_buf);
#endif
        char date_buf[32];
        std::strftime(date_buf, sizeof(date_buf), "%Y%m%d_%H%M%S", &tm_buf);
        const std::string temp_filename = target_path.filename().string() +
                                    ".temp_" + std::to_string(pseudo_random) +
                                    "_" + date_buf;
        // 4. Return the temporary file path in the same directory
        fs::path dir = target_path.parent_path();
        if (dir.empty()) {
            dir = ".";
        }
        return dir / temp_filename;
    }

    Result<WriteBundle> OutputManager::make_bundle(const std::vector<PathHandler>& handlers) {
        if (handlers.empty()) {return Result<WriteBundle>::success(std::move(WriteBundle{}));}
        WriteBundle bundle{};
        for (const auto& handler : handlers) {
            const auto &target_path = handler.target_path();
            const fs::path temp_path = generate_temp_filepath(target_path);
            std::ofstream out_file(temp_path, std::ios::binary | std::ios::trunc);
            if (!out_file.is_open()) {
                for (auto& f : bundle.files) {
                    f.stream.close();
                    std::error_code ec;
                    fs::remove(f.temp_path, ec);
                }
                return Result<WriteBundle>::error(fmt::format(
                    "Failed to open temporary file stream {}. This should not happen theoretically, "
                    "as the directory was already determined to be writable during the prior lock test.", temp_path.string()));
            }
            bundle.files.push_back({temp_path, target_path, std::move(out_file)});
        }
        return Result<WriteBundle>::success(std::move(bundle));
    }
}
