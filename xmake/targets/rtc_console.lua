target("rtc_console")
    set_kind("binary")
    vtsrtc_add_client_dependency()
    add_deps("rtc_vision_detection_protocol")
    add_packages("imgui", "yaml-cpp")
    add_installfiles(vtsrtc_path("config", "stereo_fisheye_extrinsics.yml"),
                     {prefixdir = "config"})

    add_files(
        vtsrtc_path("client", "apps", "rtc_console", "main.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "stereo_diagnostics.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "fisheye_rectification.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "stereo_gpu_renderer.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "rtc_console_options.cpp")
    )
    add_includedirs(vtsrtc_path("client", "apps", "rtc_console"))
    add_packages("nanopb")
    vtsrtc_add_json_config()
    vtsrtc_add_linux_runtime_rpath()
    if vtsrtc_on_windows() then
        add_cxflags("/utf-8", {force = true})
        add_syslinks("opengl32")
    elseif vtsrtc_on_linux() then
        add_syslinks("pthread", "GL", "dl", "asound")
    end

    after_build(function(target)
        for _, name in ipairs({"rtc.cfg", "stereo_fisheye_extrinsics.yml"}) do
            os.cp(path.join(os.projectdir(), "config", name), target:targetdir())
        end
    end)

    if vtsrtc_on_linux() then
        after_buildcmd(function(target, batchcmds)
            local test_data = path.join(os.projectdir(), "test_data")
            for _, f in ipairs({"8k16bit.pcm", "zjlabs.yuv"}) do
                local src = path.join(test_data, f)
                if os.exists(src) then
                    batchcmds:cp(src, target:targetdir())
                end
            end
        end)
    end

target("rtc_console_fisheye_tests")
    set_kind("binary")
    set_default(false)
    set_rundir(os.projectdir())
    add_packages("yaml-cpp")
    add_files(
        vtsrtc_path("client", "apps", "rtc_console", "fisheye_rectification.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "fisheye_tests.cpp")
    )
    if vtsrtc_on_windows() then
        add_cxflags("/utf-8", {force = true})
    end

target("rtc_console_options_tests")
    set_kind("binary")
    set_default(false)
    add_files(
        vtsrtc_path("client", "apps", "rtc_console", "rtc_console_options.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "rtc_console_options_tests.cpp")
    )
    add_includedirs(vtsrtc_path("client", "apps", "rtc_console"))
    vtsrtc_add_json_config()
    if vtsrtc_on_windows() then
        add_cxflags("/utf-8", {force = true})
    end

target("rtc_console_stereo_diagnostics_tests")
    set_kind("binary")
    set_default(false)
    add_files(
        vtsrtc_path("client", "apps", "rtc_console", "stereo_diagnostics.cpp"),
        vtsrtc_path("client", "apps", "rtc_console", "stereo_diagnostics_tests.cpp")
    )
    if vtsrtc_on_windows() then
        add_cxflags("/utf-8", {force = true})
    end

target("rtc_console_stereo_display_tests")
    set_kind("binary")
    set_default(false)
    add_files(vtsrtc_path(
        "client", "apps", "rtc_console", "stereo_display_geometry_tests.cpp"))
    add_includedirs(vtsrtc_path("client", "apps", "rtc_console"))

target("rtc_console_video_texture_tests")
    set_kind("binary")
    set_default(false)
    add_files(vtsrtc_path("client", "apps", "rtc_console", "video_texture_tests.cpp"))
    add_packages("imgui")
    if vtsrtc_on_windows() then
        add_cxflags("/utf-8", {force = true})
        add_syslinks("opengl32")
    elseif vtsrtc_on_linux() then
        add_syslinks("GL")
    end
