#include "stereo_gpu_renderer.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace rtc_console {
namespace {

using CreateShaderFn = GLuint(APIENTRY*)(GLenum);
using ShaderSourceFn = void(APIENTRY*)(GLuint, GLsizei, const GLchar* const*,
                                       const GLint*);
using CompileShaderFn = void(APIENTRY*)(GLuint);
using GetShaderivFn = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GetShaderInfoLogFn = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using DeleteShaderFn = void(APIENTRY*)(GLuint);
using CreateProgramFn = GLuint(APIENTRY*)();
using AttachShaderFn = void(APIENTRY*)(GLuint, GLuint);
using LinkProgramFn = void(APIENTRY*)(GLuint);
using GetProgramivFn = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GetProgramInfoLogFn = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using DeleteProgramFn = void(APIENTRY*)(GLuint);
using UseProgramFn = void(APIENTRY*)(GLuint);
using GenVertexArraysFn = void(APIENTRY*)(GLsizei, GLuint*);
using BindVertexArrayFn = void(APIENTRY*)(GLuint);
using DeleteVertexArraysFn = void(APIENTRY*)(GLsizei, const GLuint*);
using GetUniformLocationFn = GLint(APIENTRY*)(GLuint, const GLchar*);
using Uniform1iFn = void(APIENTRY*)(GLint, GLint);
using Uniform2fFn = void(APIENTRY*)(GLint, GLfloat, GLfloat);
using Uniform4fFn = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
using Uniform4fvFn = void(APIENTRY*)(GLint, GLsizei, const GLfloat*);
using DrawArraysFn = void(APIENTRY*)(GLenum, GLint, GLsizei);
using ActiveTextureFn = void(APIENTRY*)(GLenum);

template <typename Function>
bool LoadGlFunction(const char* name, Function* function) {
  *function = reinterpret_cast<Function>(SDL_GL_GetProcAddress(name));
  return *function != nullptr;
}

struct GlFunctions {
  CreateShaderFn create_shader = nullptr;
  ShaderSourceFn shader_source = nullptr;
  CompileShaderFn compile_shader = nullptr;
  GetShaderivFn get_shader_iv = nullptr;
  GetShaderInfoLogFn get_shader_info_log = nullptr;
  DeleteShaderFn delete_shader = nullptr;
  CreateProgramFn create_program = nullptr;
  AttachShaderFn attach_shader = nullptr;
  LinkProgramFn link_program = nullptr;
  GetProgramivFn get_program_iv = nullptr;
  GetProgramInfoLogFn get_program_info_log = nullptr;
  DeleteProgramFn delete_program = nullptr;
  UseProgramFn use_program = nullptr;
  GenVertexArraysFn gen_vertex_arrays = nullptr;
  BindVertexArrayFn bind_vertex_array = nullptr;
  DeleteVertexArraysFn delete_vertex_arrays = nullptr;
  GetUniformLocationFn get_uniform_location = nullptr;
  Uniform1iFn uniform_1i = nullptr;
  Uniform2fFn uniform_2f = nullptr;
  Uniform4fFn uniform_4f = nullptr;
  Uniform4fvFn uniform_4fv = nullptr;
  DrawArraysFn draw_arrays = nullptr;
  ActiveTextureFn active_texture = nullptr;

  bool Load() {
    return LoadGlFunction("glCreateShader", &create_shader) &&
           LoadGlFunction("glShaderSource", &shader_source) &&
           LoadGlFunction("glCompileShader", &compile_shader) &&
           LoadGlFunction("glGetShaderiv", &get_shader_iv) &&
           LoadGlFunction("glGetShaderInfoLog", &get_shader_info_log) &&
           LoadGlFunction("glDeleteShader", &delete_shader) &&
           LoadGlFunction("glCreateProgram", &create_program) &&
           LoadGlFunction("glAttachShader", &attach_shader) &&
           LoadGlFunction("glLinkProgram", &link_program) &&
           LoadGlFunction("glGetProgramiv", &get_program_iv) &&
           LoadGlFunction("glGetProgramInfoLog", &get_program_info_log) &&
           LoadGlFunction("glDeleteProgram", &delete_program) &&
           LoadGlFunction("glUseProgram", &use_program) &&
           LoadGlFunction("glGenVertexArrays", &gen_vertex_arrays) &&
           LoadGlFunction("glBindVertexArray", &bind_vertex_array) &&
           LoadGlFunction("glDeleteVertexArrays", &delete_vertex_arrays) &&
           LoadGlFunction("glGetUniformLocation", &get_uniform_location) &&
           LoadGlFunction("glUniform1i", &uniform_1i) &&
           LoadGlFunction("glUniform2f", &uniform_2f) &&
           LoadGlFunction("glUniform4f", &uniform_4f) &&
           LoadGlFunction("glUniform4fv", &uniform_4fv) &&
           LoadGlFunction("glDrawArrays", &draw_arrays) &&
           LoadGlFunction("glActiveTexture", &active_texture);
  }
};

const char* kVertexShader =
    "#version 130\n"
    "void main() {\n"
    "  vec2 p;\n"
    "  if (gl_VertexID == 0) p = vec2(-1.0, -1.0);\n"
    "  else if (gl_VertexID == 1) p = vec2(3.0, -1.0);\n"
    "  else p = vec2(-1.0, 3.0);\n"
    "  gl_Position = vec4(p, 0.0, 1.0);\n"
    "}\n";

const char* kFragmentShader = R"glsl(#version 130
out vec4 frag_color;
uniform sampler2D u_texture;
uniform vec4 u_bounds;
uniform vec2 u_source_size;
uniform int u_framebuffer_height;
uniform int u_pattern;
uniform int u_interleave;
uniform vec4 u_view;
uniform vec4 u_alignment;
uniform vec4 u_camera[10];

vec2 sourceUV(vec2 p, bool left_eye) {
  if (u_view.z <= 0.0) return p;
  int base = left_eye ? 0 : 5;
  vec4 k = u_camera[base];
  vec4 d = u_camera[base + 1];
  vec3 ray = vec3(u_view.xy + p * u_view.zw, 1.0);
  float direction = left_eye ? 0.5 : -0.5;
  ray.x += direction * u_alignment.z;
  ray.y += direction * (u_alignment.x + u_alignment.y * ray.x);
  mat3 inverse_rotation = mat3(u_camera[base + 2].xyz,
                               u_camera[base + 3].xyz,
                               u_camera[base + 4].xyz);
  vec3 q = inverse_rotation * ray;
  float r = length(q.xy);
  float angle = atan(r, q.z);
  float t = angle * angle;
  float scale = angle * (1.0 + t * (d.x + t * (d.y + t * (d.z + t * d.w))));
  return k.zw + k.xy * q.xy * (scale / max(r, 1e-8));
}

void main() {
  float x = floor(gl_FragCoord.x);
  bool left_eye = (mod(x, 2.0) < 1.0);
  if (u_pattern == 1 || u_pattern == 2) {
    bool white_eye = (u_pattern == 1) == left_eye;
    frag_color = white_eye ? vec4(1.0) : vec4(0.0, 0.0, 0.0, 1.0);
    return;
  }
  float y = float(u_framebuffer_height) - gl_FragCoord.y;
  vec2 size = max(u_bounds.zw - u_bounds.xy, vec2(1.0));
  vec2 local = clamp((vec2(gl_FragCoord.x, y) - u_bounds.xy) / size,
                    vec2(0.0), vec2(0.999999));
  if (u_pattern == 3) {
    float eye_x = fract(local.x * 0.5) * 24.0;
    float eye_y = local.y * 14.0;
    bool line = fract(eye_x) < 0.035 || fract(eye_y) < 0.035;
    float mark = line ? 1.0 : 0.04;
    frag_color = vec4(mark, mark, mark, 1.0);
    return;
  }

  vec2 eye_size = u_source_size * vec2(0.5, 1.0);
  float columns = floor(size.x * 0.5);
  float column = floor((x - u_bounds.x) * 0.5);
  if (u_interleave == 0) {
    left_eye = x - u_bounds.x < columns;
    column = x - u_bounds.x - (left_eye ? 0.0 : columns);
    if (!left_eye) columns = size.x - columns;
  } else {
    columns = floor((size.x + 1.0 - mod(x - u_bounds.x, 2.0)) * 0.5);
  }
  if (u_pattern == 4) left_eye = true;
  if (u_pattern == 5) left_eye = false;
  vec2 count = vec2(max(columns, 1.0), size.y);
  vec2 center = vec2((column + 0.5) / count.x, local.y);
  vec2 footprint = step(eye_size, count);
  vec2 offset = (1.0 - footprint) * 0.25 / count;
  vec2 margin = 0.5 / eye_size;
  vec4 color = vec4(0.0);
  for (int iy = 0; iy < 2; ++iy) {
    for (int ix = 0; ix < 2; ++ix) {
      vec2 p = center + (vec2(ix, iy) * 2.0 - 1.0) * offset;
      vec2 uv = clamp(sourceUV(p, left_eye), margin, 1.0 - margin);
      uv.x = uv.x * 0.5 + (left_eye ? 0.0 : 0.5);
      color += texture2D(u_texture, uv);
    }
  }
  frag_color = color * 0.25;
}
)glsl";

std::string ShaderLog(GlFunctions* gl, GLuint shader) {
  GLint length = 0;
  gl->get_shader_iv(shader, GL_INFO_LOG_LENGTH, &length);
  if (length <= 1) {
    return std::string();
  }
  std::vector<GLchar> buffer(static_cast<size_t>(length), '\0');
  GLsizei written = 0;
  gl->get_shader_info_log(shader, length, &written, buffer.data());
  return std::string(buffer.data(), static_cast<size_t>(written));
}

std::string ProgramLog(GlFunctions* gl, GLuint program) {
  GLint length = 0;
  gl->get_program_iv(program, GL_INFO_LOG_LENGTH, &length);
  if (length <= 1) {
    return std::string();
  }
  std::vector<GLchar> buffer(static_cast<size_t>(length), '\0');
  GLsizei written = 0;
  gl->get_program_info_log(program, length, &written, buffer.data());
  return std::string(buffer.data(), static_cast<size_t>(written));
}

}  // namespace

struct StereoGpuRenderer::Impl {
  struct DrawData {
    Impl* renderer = nullptr;
    GLuint texture = 0;
    int source_width = 0;
    int source_height = 0;
    int framebuffer_width = 0;
    int framebuffer_height = 0;
    ImVec4 bounds;
    ImVec4 clip_rect;
    bool interleave = true;
    RectifiedView view;
    const FisheyeRectification* calibration = nullptr;
    StereoTestPattern pattern = StereoTestPattern::kNormal;
  };

  GlFunctions gl;
  GLuint program = 0;
  GLuint vertex_array = 0;
  GLint texture_uniform = -1;
  GLint bounds_uniform = -1;
  GLint source_size_uniform = -1;
  GLint framebuffer_height_uniform = -1;
  GLint interleave_uniform = -1;
  GLint view_uniform = -1;
  GLint alignment_uniform = -1;
  GLint camera_uniform = -1;
  GLint pattern_uniform = -1;
  bool ready = false;
  std::string diagnostic;
  std::vector<std::unique_ptr<DrawData>> draw_data;

  static void DrawCallback(const ImDrawList*, const ImDrawCmd* command) {
    if (!command || !command->UserCallbackData) {
      return;
    }
    DrawData* data = static_cast<DrawData*>(command->UserCallbackData);
    Impl* renderer = data->renderer;
    if (!renderer || !renderer->ready) {
      return;
    }

    const int left = std::max(
        0, static_cast<int>(std::floor(std::max(data->bounds.x,
                                                data->clip_rect.x))));
    const int top = std::max(
        0, static_cast<int>(std::floor(std::max(data->bounds.y,
                                                data->clip_rect.y))));
    const int right = std::min(
        data->framebuffer_width,
        static_cast<int>(std::ceil(std::min(data->bounds.z,
                                             data->clip_rect.z))));
    const int bottom = std::min(
        data->framebuffer_height,
        static_cast<int>(std::ceil(std::min(data->bounds.w,
                                             data->clip_rect.w))));
    if (right <= left || bottom <= top) {
      return;
    }

    renderer->gl.use_program(renderer->program);
    renderer->gl.active_texture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, data->texture);
    renderer->gl.bind_vertex_array(renderer->vertex_array);
    glViewport(0, 0, data->framebuffer_width, data->framebuffer_height);
    glEnable(GL_SCISSOR_TEST);
    glScissor(left, data->framebuffer_height - bottom, right - left,
              bottom - top);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    renderer->gl.uniform_1i(renderer->texture_uniform, 0);
    renderer->gl.uniform_4f(renderer->bounds_uniform, data->bounds.x,
                            data->bounds.y, data->bounds.z, data->bounds.w);
    renderer->gl.uniform_2f(renderer->source_size_uniform,
                            static_cast<GLfloat>(data->source_width),
                            static_cast<GLfloat>(data->source_height));
    renderer->gl.uniform_1i(renderer->framebuffer_height_uniform,
                            data->framebuffer_height);
    renderer->gl.uniform_1i(renderer->pattern_uniform,
                            static_cast<int>(data->pattern));
    renderer->gl.uniform_1i(renderer->interleave_uniform, data->interleave);
    const auto& view = data->view;
    renderer->gl.uniform_4f(renderer->alignment_uniform,
                            static_cast<float>(view.alignment.center),
                            static_cast<float>(view.alignment.rise),
                            static_cast<float>(view.alignment.disparity), 0);
    renderer->gl.uniform_4f(renderer->view_uniform, static_cast<float>(view.left),
                            static_cast<float>(view.top), static_cast<float>(view.width),
                            static_cast<float>(view.height));
    if (data->calibration) {
      // 每眼依次上传归一化内参、四个畸变系数和旋转矩阵的三行。
      // GLSL 按列构造矩阵，恰好得到反投影用的转置矩阵。
      GLfloat camera[40] = {};
      for (int i = 0; i < 2; ++i) {
        auto* dst = camera + 20 * i;
        const auto& eye = data->calibration->eye(i);
        for (int j = 0; j < 4; ++j) {
          dst[j] = static_cast<GLfloat>(eye.intrinsics[j]);
          dst[4 + j] = static_cast<GLfloat>(eye.distortion[j]);
        }
        for (int j = 0; j < 9; ++j) {
          dst[8 + (j / 3) * 4 + j % 3] = static_cast<GLfloat>(eye.rotation[j]);
        }
      }
      renderer->gl.uniform_4fv(renderer->camera_uniform, 10, camera);
    }
    renderer->gl.draw_arrays(GL_TRIANGLES, 0, 3);
  }
};

StereoGpuRenderer::StereoGpuRenderer() : impl_(new Impl()) {}
StereoGpuRenderer::~StereoGpuRenderer() { Shutdown(); }

bool StereoGpuRenderer::Initialize() {
  Shutdown();
  impl_.reset(new Impl());
  if (!impl_->gl.Load()) {
    impl_->diagnostic = "required OpenGL entry points are unavailable";
    return false;
  }

  const auto compile = [this](GLenum type, const char* source,
                             const char* shader_name) -> GLuint {
    GLuint shader = impl_->gl.create_shader(type);
    if (shader == 0) {
      impl_->diagnostic = std::string("failed to create ") + shader_name;
      return 0;
    }
    impl_->gl.shader_source(shader, 1, &source, nullptr);
    impl_->gl.compile_shader(shader);
    GLint compiled = GL_FALSE;
    impl_->gl.get_shader_iv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
      impl_->diagnostic = std::string(shader_name) + " compilation failed: " +
                          ShaderLog(&impl_->gl, shader);
      impl_->gl.delete_shader(shader);
      return 0;
    }
    return shader;
  };

  const GLuint vertex_shader =
      compile(GL_VERTEX_SHADER, kVertexShader, "vertex shader");
  const GLuint fragment_shader =
      compile(GL_FRAGMENT_SHADER, kFragmentShader, "fragment shader");
  if (vertex_shader == 0 || fragment_shader == 0) {
    if (vertex_shader != 0) {
      impl_->gl.delete_shader(vertex_shader);
    }
    if (fragment_shader != 0) {
      impl_->gl.delete_shader(fragment_shader);
    }
    return false;
  }

  impl_->program = impl_->gl.create_program();
  if (impl_->program == 0) {
    impl_->gl.delete_shader(vertex_shader);
    impl_->gl.delete_shader(fragment_shader);
    impl_->diagnostic = "failed to create stereo shader program";
    return false;
  }
  impl_->gl.attach_shader(impl_->program, vertex_shader);
  impl_->gl.attach_shader(impl_->program, fragment_shader);
  impl_->gl.link_program(impl_->program);
  impl_->gl.delete_shader(vertex_shader);
  impl_->gl.delete_shader(fragment_shader);
  GLint linked = GL_FALSE;
  impl_->gl.get_program_iv(impl_->program, GL_LINK_STATUS, &linked);
  if (linked != GL_TRUE) {
    impl_->diagnostic = "stereo shader link failed: " +
                        ProgramLog(&impl_->gl, impl_->program);
    impl_->gl.delete_program(impl_->program);
    impl_->program = 0;
    return false;
  }

  impl_->texture_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_texture");
  impl_->bounds_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_bounds");
  impl_->source_size_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_source_size");
  impl_->framebuffer_height_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_framebuffer_height");
  impl_->interleave_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_interleave");
  impl_->view_uniform = impl_->gl.get_uniform_location(impl_->program, "u_view");
  impl_->alignment_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_alignment");
  impl_->camera_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_camera[0]");
  impl_->pattern_uniform =
      impl_->gl.get_uniform_location(impl_->program, "u_pattern");
  impl_->gl.gen_vertex_arrays(1, &impl_->vertex_array);
  impl_->ready = impl_->vertex_array != 0 && impl_->texture_uniform >= 0 &&
                 impl_->bounds_uniform >= 0 &&
                 impl_->source_size_uniform >= 0 &&
                 impl_->framebuffer_height_uniform >= 0 &&
                 impl_->interleave_uniform >= 0 && impl_->view_uniform >= 0 &&
                 impl_->alignment_uniform >= 0 && impl_->camera_uniform >= 0 &&
                 impl_->pattern_uniform >= 0;
  if (!impl_->ready) {
    impl_->diagnostic = "failed to initialize stereo shader uniforms or VAO";
  } else {
    impl_->diagnostic.clear();
  }
  return impl_->ready;
}

void StereoGpuRenderer::BeginFrame() { impl_->draw_data.clear(); }

void StereoGpuRenderer::Shutdown() {
  if (!impl_) {
    return;
  }
  impl_->draw_data.clear();
  if (impl_->vertex_array != 0 && impl_->gl.delete_vertex_arrays) {
    impl_->gl.delete_vertex_arrays(1, &impl_->vertex_array);
    impl_->vertex_array = 0;
  }
  if (impl_->program != 0 && impl_->gl.delete_program) {
    impl_->gl.delete_program(impl_->program);
    impl_->program = 0;
  }
  impl_->ready = false;
}

bool StereoGpuRenderer::available() const { return impl_ && impl_->ready; }

const std::string& StereoGpuRenderer::error_message() const {
  static const std::string kNoRenderer = "stereo renderer is not initialized";
  return impl_ ? impl_->diagnostic : kNoRenderer;
}

void StereoGpuRenderer::AddStereoImage(
    ImDrawList* draw_list,
    unsigned int texture,
    int source_width,
    int source_height,
    const ImVec2& image_min,
    const ImVec2& image_max,
    int framebuffer_width,
    int framebuffer_height,
    const ImVec2& display_pos,
    const ImVec2& framebuffer_scale,
    StereoTestPattern pattern,
    bool interleave,
    const FisheyeRectification* calibration,
    const RectifiedView& view) {
  if (!available() || !draw_list || framebuffer_width <= 0 ||
      framebuffer_height <= 0 || image_max.x <= image_min.x ||
      image_max.y <= image_min.y) {
    return;
  }

  std::unique_ptr<Impl::DrawData> data(new Impl::DrawData());
  data->renderer = impl_.get();
  data->texture = texture;
  data->source_width = source_width;
  data->source_height = source_height;
  data->framebuffer_width = framebuffer_width;
  data->framebuffer_height = framebuffer_height;
  data->pattern = interleave ? pattern : StereoTestPattern::kNormal;
  data->interleave = interleave;
  data->calibration = calibration;
  data->view = calibration ? view : RectifiedView{};
  data->bounds = ImVec4(
      std::floor((image_min.x - display_pos.x) * framebuffer_scale.x + 0.5f),
      std::floor((image_min.y - display_pos.y) * framebuffer_scale.y + 0.5f),
      std::floor((image_max.x - display_pos.x) * framebuffer_scale.x + 0.5f),
      std::floor((image_max.y - display_pos.y) * framebuffer_scale.y + 0.5f));

  const ImVec2 clip_min = draw_list->GetClipRectMin();
  const ImVec2 clip_max = draw_list->GetClipRectMax();
  data->clip_rect = ImVec4(
      (clip_min.x - display_pos.x) * framebuffer_scale.x,
      (clip_min.y - display_pos.y) * framebuffer_scale.y,
      (clip_max.x - display_pos.x) * framebuffer_scale.x,
      (clip_max.y - display_pos.y) * framebuffer_scale.y);

  Impl::DrawData* raw_data = data.get();
  impl_->draw_data.push_back(std::move(data));
  draw_list->AddCallback(&Impl::DrawCallback, raw_data);
  draw_list->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
}

}  // namespace rtc_console
