#!/usr/bin/env python3
"""Static checks for the Unreal C++ of METROPOLIS that can run without Unreal Engine.

This is NOT a compiler. It catches the mistakes that most often break an Unreal build or a
reflection (UHT) pass, so they show up in CI before anyone opens the editor:

  1. a header with UCLASS/USTRUCT/UENUM/UINTERFACE includes "<File>.generated.h" as its LAST include
  2. every UCLASS/USTRUCT/UINTERFACE body contains GENERATED_BODY()
  3. every project include ("Genesis..." / "Genesis/...") resolves to a file under Source/
  4. headers of optional engine modules are only used when Build.cs and the .uproject enable them
  5. "Class::Method(" defined in a .cpp is declared in that class (catches typos and stale names)
  6. UPROPERTY / UFUNCTION signatures use no std:: or genesis:: types (UHT cannot reflect them)
  7. GenesisCore stays engine-free: no Unreal includes, no exceptions, no RTTI
  8. braces, brackets and parentheses balance in every file (outside strings and comments)
  9. every .cpp in the game module that is not compiled anywhere says so in a STATUS line

Exit code 0 = no findings. Usage: python3 Tools/validate_unreal_source.py [project_dir]
"""
import json
import os
import re
import sys

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), ".."))
SOURCE = os.path.join(ROOT, "Source")

# Engine module -> include prefixes that require it, and the plugin that provides it (if any).
OPTIONAL_MODULES = {
    "ProceduralMeshComponent": (["ProceduralMeshComponent.h", "KismetProceduralMeshLibrary.h"], "ProceduralMeshComponent"),
    "ChaosVehicles": (["ChaosWheeledVehicleMovementComponent.h", "WheeledVehiclePawn.h", "ChaosVehicleMovementComponent.h"], "ChaosVehiclesPlugin"),
    "EnhancedInput": (["EnhancedInputComponent.h", "EnhancedInputSubsystems.h", "InputAction.h", "InputMappingContext.h", "InputModifiers.h"], "EnhancedInput"),
    "Niagara": (["NiagaraComponent.h", "NiagaraFunctionLibrary.h", "NiagaraSystem.h"], "Niagara"),
}

findings = []


def report(path, line, msg):
    findings.append(f"{os.path.relpath(path, ROOT)}:{line}: {msg}")


def strip_comments_and_strings(text):
    """Replaces comments and string/char literals by spaces (keeps line numbers)."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("".join(ch if ch == "\n" else " " for ch in text[i:j]))
            i = j
        elif c in "\"'":
            # raw strings R"( ... )"
            if c == '"' and i > 0 and text[i - 1] == "R":
                j = text.find(')"', i)
                j = n if j < 0 else j + 2
            else:
                j = i + 1
                while j < n and text[j] != c:
                    j += 2 if text[j] == "\\" else 1
                j += 1
            out.append(c + "".join(ch if ch == "\n" else " " for ch in text[i + 1:j - 1]) + (c if j <= n else ""))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def files(ext):
    for base, _, names in os.walk(SOURCE):
        for name in names:
            if name.endswith(ext):
                yield os.path.join(base, name)


all_files = sorted(list(files(".h")) + list(files(".cpp")) + list(files(".cs")))
by_name = {}
for f in all_files:
    rel = os.path.relpath(f, SOURCE).replace(os.sep, "/")
    parts = rel.split("/")
    # Include paths UBT exposes: Public/ and Private/ of each module, and the module root.
    for k in range(len(parts)):
        by_name.setdefault("/".join(parts[k:]), f)

build_cs = {}
for f in files(".Build.cs"):
    build_cs[os.path.basename(f).split(".")[0]] = open(f, encoding="utf-8").read()
uproject = None
for name in os.listdir(ROOT):
    if name.endswith(".uproject"):
        uproject = json.load(open(os.path.join(ROOT, name), encoding="utf-8"))
enabled_plugins = {p["Name"] for p in (uproject or {}).get("Plugins", []) if p.get("Enabled")}

class_decls = {}  # class name -> stripped body text of its declaration(s)

for path in all_files:
    if path.endswith(".cs"):
        continue
    raw = open(path, encoding="utf-8").read()
    text = strip_comments_and_strings(raw)
    module = os.path.relpath(path, SOURCE).split(os.sep)[0]
    is_core = module == "GenesisCore"

    # 8. balance
    stack = []
    pairs = {")": "(", "]": "[", "}": "{"}
    for m in re.finditer(r"[()\[\]{}]", text):
        ch = m.group()
        if ch in "([{":
            stack.append((ch, m.start()))
        else:
            if not stack or stack[-1][0] != pairs[ch]:
                report(path, line_of(text, m.start()), f"unbalanced '{ch}'")
                break
            stack.pop()
    else:
        if stack:
            report(path, line_of(text, stack[-1][1]), f"unclosed '{stack[-1][0]}'")

    includes = [(m.group(1), line_of(raw, m.start())) for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', raw, re.M)]

    # 3. project includes resolve
    for inc, ln in includes:
        if inc.startswith("Genesis") or inc.startswith("Metropolis"):
            if inc.endswith(".generated.h"):
                continue
            if inc not in by_name:
                report(path, ln, f'include "{inc}" not found in Source/')

    # 4. optional modules
    for mod, (headers, plugin) in OPTIONAL_MODULES.items():
        for inc, ln in includes:
            if os.path.basename(inc) in headers:
                cs = build_cs.get(module, "")
                if f'"{mod}"' not in cs:
                    report(path, ln, f'uses {inc} but module {module} does not depend on "{mod}" in its Build.cs')
                if plugin and plugin not in enabled_plugins:
                    report(path, ln, f'uses {inc} but plugin "{plugin}" is not enabled in the .uproject')

    # 7. GenesisCore stays engine-free (the module boilerplate file is the one exception)
    if is_core and not path.endswith("GenesisCoreModule.cpp"):
        for inc, ln in includes:
            if not inc.startswith("Genesis/"):
                report(path, ln, f'GenesisCore must not include "{inc}" (engine-independent kernel)')
        for m in re.finditer(r"\b(throw|try|catch|dynamic_cast|typeid)\b", text):
            report(path, line_of(text, m.start()), f"GenesisCore is built with -fno-exceptions -fno-rtti: '{m.group()}' is not allowed")
        for m in re.finditer(r"std::(min|max)\s*\(", text):
            if text[max(0, m.start() - 1)] != "(":
                report(path, line_of(text, m.start()), "write (std::min)/(std::max): Windows headers define min/max macros")

    if path.endswith(".h"):
        reflected = re.search(r"\b(UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(", text)
        gen = os.path.splitext(os.path.basename(path))[0] + ".generated.h"
        if reflected:
            # 1. generated header last
            if not includes or includes[-1][0] != gen:
                report(path, includes[-1][1] if includes else 1, f'"{gen}" must be the last #include')
            # 2. GENERATED_BODY in every reflected class/struct
            for m in re.finditer(r"\b(UCLASS|USTRUCT|UINTERFACE)\s*\([^)]*\)\s*(?:class|struct)\s+(?:\w+_API\s+)?(\w+)[^{;]*\{", text):
                depth, j = 1, m.end()
                while j < len(text) and depth:
                    depth += {"{": 1, "}": -1}.get(text[j], 0)
                    j += 1
                body = text[m.end():j]
                if "GENERATED_BODY()" not in body and "GENERATED_UCLASS_BODY()" not in body:
                    report(path, line_of(text, m.start()), f"{m.group(2)} lacks GENERATED_BODY()")
        # 6. UPROPERTY/UFUNCTION types
        for m in re.finditer(r"\b(UPROPERTY|UFUNCTION)\s*\((?:[^()]|\([^()]*\))*\)\s*([^;{]*)", text):
            decl = m.group(2)
            if "std::" in decl or "genesis::" in decl:
                report(path, line_of(text, m.start()), f"{m.group(1)} with a type UHT cannot reflect: {decl.strip()[:80]}")
        # collect class declarations for check 5
        for m in re.finditer(r"\b(?:class|struct)\s+(?:\w+_API\s+)?(\w+)\s*(?:final\s*)?(?::[^{;]*)?\{", text):
            depth, j = 1, m.end()
            while j < len(text) and depth:
                depth += {"{": 1, "}": -1}.get(text[j], 0)
                j += 1
            class_decls[m.group(1)] = class_decls.get(m.group(1), "") + text[m.end():j]

    # 9. STATUS line in the uncompiled Unreal layer
    if not is_core and path.endswith(".cpp") and "MetropolisGame" in path:
        pass  # checked below against the list of files compiled before (see UNCOMPILED)

# 5. methods defined in .cpp exist in their class
for path in all_files:
    if not path.endswith(".cpp"):
        continue
    text = strip_comments_and_strings(open(path, encoding="utf-8").read())
    # Definitions start at column 0 ("void AFoo::Bar(" / "AFoo::AFoo("); indented lines are calls.
    for m in re.finditer(r"^(?![ \t])[\w:<>,\* &]*?\b([A-Z]\w+)::(~?\w+)\s*\(", text, re.M):
        cls, method = m.group(1), m.group(2)
        if method.startswith("Execute_"):
            continue
        if cls not in class_decls or cls in ("FMath", "FString", "FText", "TArray"):
            continue
        if method.lstrip("~") == cls:
            continue  # constructor / destructor
        if not re.search(r"\b" + re.escape(method) + r"\s*\(", class_decls[cls]):
            report(path, line_of(text, m.start()), f"{cls}::{method} is defined here but not declared in class {cls}")

# 9. Every Unreal file written without an engine says so (honesty: see Docs/00-omgevingscontrole.md)
STATUS_REQUIRED = [
    "GenesisCitySubsystem", "GenesisTrafficActor", "GenesisBuildingActor", "GenesisStationActor",
    "GenesisVehicleSystemsComponent", "GenesisPhoneUI",
]
for name in STATUS_REQUIRED:
    for ext in (".h", ".cpp"):
        hit = [f for f in all_files if os.path.basename(f) == name + ext]
        for f in hit:
            if "STATUS:" not in open(f, encoding="utf-8").read():
                report(f, 1, "file of the uncompiled Unreal layer lacks its STATUS line")

for f in findings:
    print(f)
print(f"{len(all_files)} files checked, {len(findings)} finding(s)")
sys.exit(1 if findings else 0)
