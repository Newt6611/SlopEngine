---
title: GPU Device
tags:
  - graphics
---

# GPU Device

視窗已經出現在桌面上，只能證明視窗系統能顯示它。即使作業系統用 GPU 合成桌面，應用程式也可能還沒建立自己的 GPU device。

## 從舊 API 回想

在 D3D11，建立 texture 會呼叫 `device->CreateTexture2D(...)`，發出繪製指令則用 `context->Draw(...)`。這兩個呼叫的接收者不同，因為建立資源與使用資源是兩種工作。

在 OpenGL，`glDrawArrays(...)` 沒有接收 context 參數。它使用目前綁定到呼叫執行緒的 current context。比較 API 時，可以先問「這個呼叫依賴哪些狀態？它從哪裡取得這些狀態？」

## 讀 SDL3 GPU 的函式簽名

`SDL_CreateGPUDevice(format_flags, debug_mode, name)` 建立應用程式操作 GPU 的環境。它不需要視窗。第一個參數描述應用程式能提供哪些 shader 格式，讓 SDL 選擇相容的 backend。

`SDL_ClaimWindowForGPUDevice(device, window)` 才把兩者連起來，為該視窗建立 swapchain，供後續呈現影像使用。

> [!question]- 只建立 GPU device，能從視窗外觀看出成功嗎？
> 不能。可以先檢查回傳值，成功後用 `SDL_GetGPUDeviceDriver` 查詢 backend，失敗則讀取 `SDL_GetError()`。畫面有沒有變化是另一個問題。

## References

- [SDL_CreateGPUDevice](https://wiki.libsdl.org/SDL3/SDL_CreateGPUDevice)
- [SDL_ClaimWindowForGPUDevice](https://wiki.libsdl.org/SDL3/SDL_ClaimWindowForGPUDevice)
- [Direct3D 11 Devices](https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-devices-intro)
- [OpenGL Context](https://wikis.khronos.org/opengl/OpenGL_Context)
