"""Writes uwp/third_party/imgui_impl_dx11_uwp.cpp: upstream's pinned ImGui DX11 backend with its two D3DCompile() calls
replaced by precompiled shader bytecode (ImGui_vs.h / ImGui_ps.h, built by fxc from uwp/app/ImGui.hlsl), because
d3dcompiler is not something the console app can rely on. Everything else is the stock file (MIT, (c) Omar Cornut)."""
import os
import re
import sys

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, "..", "external", "daytona-recomp", "extern", "imgui", "backends", "imgui_impl_dx11.cpp")
dst = os.path.join(here, "..", "uwp", "third_party", "imgui_impl_dx11_uwp.cpp")
s = open(src, encoding="utf-8").read()

s = s.replace("#include <d3dcompiler.h>\n", '#include "ImGui_vs.h" // precompiled by fxc, see scripts/make-imgui-backend.py\n#include "ImGui_ps.h"\n')
s = re.sub(r'#ifdef _MSC_VER\n#pragma comment\(lib, "d3dcompiler"\)[^\n]*\n#endif\n', "", s)
s = s.replace("\nbool    ImGui_ImplDX11_CreateDeviceObjects()", """
namespace {
struct StaticBlob { // what the compiled-shader code below needs of an ID3DBlob
    const void* p; size_t n;
    const void* GetBufferPointer() const { return p; }
    size_t GetBufferSize() const { return n; }
    void Release() {}
};
}

bool    ImGui_ImplDX11_CreateDeviceObjects()""", 1)
s = s.replace("        ID3DBlob* vertexShaderBlob;\n", "        StaticBlob vsBlob{g_ImGuiVS, sizeof g_ImGuiVS};\n        StaticBlob* vertexShaderBlob = &vsBlob;\n", 1)
s = s.replace("        ID3DBlob* pixelShaderBlob;\n", "        StaticBlob psBlob{g_ImGuiPS, sizeof g_ImGuiPS};\n        StaticBlob* pixelShaderBlob = &psBlob;\n", 1)
s, n1 = re.subn(r'        if \(FAILED\(D3DCompile\(vertexShader[^\n]*\n[^\n]*\n', "", s)
s, n2 = re.subn(r'        if \(FAILED\(D3DCompile\(pixelShader[^\n]*\n[^\n]*\n', "", s)
if (n1, n2) != (1, 1) or "D3DCompile(" in s.replace("// By using D3DCompile()", ""):
    # the only remaining mentions may be in comments
    left = [l for l in s.splitlines() if "D3DCompile(" in l and not l.strip().startswith("//")]
    if (n1, n2) != (1, 1) or left:
        sys.exit(f"patch did not apply cleanly: {n1} {n2} {left}")
s = "// PATCHED COPY of imgui/backends/imgui_impl_dx11.cpp: precompiled shaders instead of D3DCompile (scripts/make-imgui-backend.py).\n" + s
os.makedirs(os.path.dirname(dst), exist_ok=True)
open(dst, "w", encoding="utf-8", newline="\n").write(s)
print("wrote", os.path.normpath(dst))
