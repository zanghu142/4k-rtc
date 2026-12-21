#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include "video_texture.h"

#include <array>
#include <iostream>

namespace {

using Row = std::array<unsigned char, 12>;

bool CheckUpload(const Row& input, const Row& expected, bool allocate) {
  rtc_console::UploadVideoTexture(3, 1, input.data(), allocate);
  Row actual{};
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, actual.data());
  const GLenum error = glGetError();
  if (error != GL_NO_ERROR || actual != expected) {
    std::cerr << (allocate ? "First frame" : "Updated frame")
              << " failed, GL error " << error << ", RGBA bytes:";
    for (unsigned char byte : actual) {
      std::cerr << " " << static_cast<int>(byte);
    }
    std::cerr << std::endl;
    return false;
  }
  return true;
}

bool TestVideoTexture() {
  GLuint texture = 0;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  // 输入是 WebRTC 的 kBGRA 内存字节，读回时按 RGBA 检查每个通道。
  const bool grayscale = CheckUpload(
      {{255, 0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255}},
      {{0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}}, true);
  const bool colors = CheckUpload(
      {{255, 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255}},
      {{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255}}, false);
  glDeleteTextures(1, &texture);
  return grayscale && colors;
}

}  // 匿名命名空间

int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    std::cerr << SDL_GetError() << std::endl;
    return 1;
  }
  SDL_Window* window = SDL_CreateWindow("Video texture test", 16, 16,
                                        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
  bool passed = false;
  if (context) {
    passed = TestVideoTexture();
    SDL_GL_DestroyContext(context);
  } else {
    std::cerr << SDL_GetError() << std::endl;
  }
  if (window) {
    SDL_DestroyWindow(window);
  }
  SDL_Quit();
  return passed ? 0 : 1;
}
