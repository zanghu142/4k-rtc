#pragma once

#include <SDL3/SDL_opengl.h>

namespace rtc_console {

inline void UploadVideoTexture(int width, int height,
                               const unsigned char* pixels, bool allocate) {
  // WebRTC 的 kBGRA 在小端平台按 A、R、G、B 存储。
  // 按 32 位整数从高位读取 B、G、R、A，避免把透明度当成蓝色。
  constexpr GLenum kPixelType = GL_UNSIGNED_INT_8_8_8_8;
  if (allocate) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA,
                 kPixelType, pixels);
  } else {
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_BGRA,
                    kPixelType, pixels);
  }
}

}  // 命名空间 rtc_console
