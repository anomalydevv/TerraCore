"""Build and publish an isolated source snapshot, never the developer's index."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import zipfile
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[1]
REPO = "anomalydevv/TerraCore"
URL = "https://github.com/" + REPO + ".git"
OUT = ROOT / "build/publish"
EXE = ROOT / "TerraCore.exe"
ARCHIVE = OUT / "TerraCore-Windows.zip"
NOTES = OUT / "release.md"
CACHE = ROOT / "work/terracore-publish"
SOURCES = ("app", "game", "engine", "assets", "tests", "tools", "docs/screenshots")
EXT = {".cs", ".ps1", ".c", ".inc", ".h", ".py", ".fs", ".vs", ".glb", ".blend", ".png", ".bin", ".wav", ".json"}
BASE = [".mailmap", "CMakeLists.txt", ".gitignore", "README.md", "MIMARI.md", "MIKSER.md", "SURUM.md", "run.bat", "run-valley.bat", "GitHub-Guncelle.bat"]


def run(*args, cwd=ROOT, capture=False):
    result = subprocess.run(args, cwd=cwd, check=True, stdout=subprocess.PIPE if capture else None,
                            encoding="utf8", errors="replace")
    return result.stdout.strip() if capture else None


def git(*args):
    return run("git", "-c", "credential.helper=", "-c", "credential.helper=!gh auth git-credential",
               "-c", "core.autocrlf=false", *args, cwd=CACHE, capture=True)


def source_files():
    names = list(BASE)
    for folder in SOURCES:
        for f in (ROOT / folder).rglob("*"):
            if not f.is_file() or f.is_symlink() or not f.resolve().is_relative_to(ROOT):
                continue
            if f.name == "link_launcher.py" or "__pycache__" in f.parts:
                continue
            if f.suffix.lower() in EXT or f.name == "CMakeLists.txt":
                names.append(f.relative_to(ROOT).as_posix())
    return sorted(names)


def prepare():
    OUT.mkdir(exist_ok=True, parents=True)
    CACHE.mkdir(exist_ok=True, parents=True)
    if not (CACHE / ".git").is_dir():
        git("init", "-q", "-b", "main")
    if git("rev-parse", "--show-toplevel").lower() != CACHE.as_posix().lower():
        raise RuntimeError("Geçersiz yayın klasörü")
    names = source_files()
    for name in names:
        dest = CACHE / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, dest)
    previous = set(git("ls-files").splitlines())
    for name in previous.difference(names):
        if any(name.startswith(folder + "/") for folder in SOURCES) and (CACHE / name).is_file():
            (CACHE / name).unlink()
    git("add", "-A", "--", *BASE, *SOURCES)
    if set(git("ls-files").splitlines()) != set(names):
        raise RuntimeError("Kaynak listesi beklenen dosyalarla eşleşmiyor.")
    tree = git("write-tree")
    changed = git("diff", "--cached", "--name-only").splitlines()
    with zipfile.ZipFile(ARCHIVE, "w", zipfile.ZIP_DEFLATED) as bundle:
        bundle.write(EXE, EXE.name)
        bundle.write(ROOT / "Tarif.exe","Tarif.exe")
        bundle.write(ROOT / "SURUM.md","SURUM.md")
        for name in names:
            if (name.startswith("assets/") and not name.endswith(".blend")) or name.startswith("docs/screenshots/") or name in ("run.bat", "run-valley.bat"):
                bundle.write(CACHE / name, name)
        for license_path in ("build/raylib/LICENSE", "build/game/_deps/raylib-src/LICENSE"):
            if (ROOT / license_path).is_file():
                bundle.write(ROOT / license_path, "raylib-LICENSE.txt")
                break
    with zipfile.ZipFile(ARCHIVE) as bundle:
        if bundle.testzip() or bundle.read(EXE.name) != EXE.read_bytes():
            raise RuntimeError("ZIP doğrulanamadı.")
    digest = hashlib.sha256(EXE.read_bytes()).hexdigest()
    tag = "v" + datetime.now(timezone.utc).strftime("%Y.%m.%d-") + tree[:8] + "-" + digest[:6]
    if changed:
        summary = ["## TerraCore " + tag, ""]
        if "SURUM.md" in changed:
            notes = (CACHE / "SURUM.md").read_text(encoding="utf-8-sig").strip()
            summary.append(notes.replace("](docs/screenshots/", f"](https://raw.githubusercontent.com/{REPO}/{tag}/docs/screenshots/"))
        summary.extend(["", "### Güncellenen bölümler"])
        for name, label in zip(SOURCES, ("Başlatıcı", "Oyun", "Motor", "Görsel ve ses dosyaları", "Testler", "Araçlar")):
            count = sum(f.startswith(name + "/") for f in changed)
            if count:
                summary.append(f"- {label} ({count} dosya)")
        summary.extend(["", f"Toplam {len(changed)} kaynak dosyası değişti."])
        if not NOTES.exists() or tag not in NOTES.read_text(encoding="utf8"):
            NOTES.write_text("\n".join(summary), encoding="utf8")
    if not NOTES.exists() or tag not in NOTES.read_text(encoding="utf8"):
        NOTES.write_text("## TerraCore " + tag + "\nWindows derlemesi yenilendi.", encoding="utf8")
    footer = "\n\n### Kurulum\nTerraCore-Windows.zip paketini çıkarıp run.bat ile açın. EXE tek başına assets klasörünü gerektirir.\n\nEXE SHA-256 " + digest + "\n"
    NOTES.write_text(NOTES.read_text(encoding="utf8").split("\n\n### Kurulum")[0] + footer, encoding="utf8")
    print(f"{len(names)} kaynak dosyası hazır. {ARCHIVE}")
    return tree, tag


def publish(tree, tag):
    run("gh", "auth", "status", "--hostname", "github.com", capture=True)
    meta = json.loads(run("gh", "repo", "view", REPO, "--json", "isEmpty,defaultBranchRef,viewerPermission", capture=True))
    if meta["viewerPermission"] not in ("ADMIN","WRITE","MAINTAIN"):
        raise RuntimeError("GitHub yazma yetkisi gerekli.")
    branch = meta["defaultBranchRef"]["name"] or "main"
    if branch != "main":
        raise RuntimeError("Uzak varsayılan dal main değil. Yayın durdu.")
    has_head = bool(git("branch", "--list", "main"))
    if not meta["isEmpty"]:
        git("fetch", "--no-tags", URL, "refs/heads/main")
        remote = git("rev-parse", "FETCH_HEAD")
        if not has_head:
            if git("rev-parse", "FETCH_HEAD^{tree}") != tree:
                raise RuntimeError("Uzak depo dolu ve yerel yayın geçmişi bulunamadı.")
            git("reset", "--soft", remote)
            has_head = True
        git("merge-base", "--is-ancestor", remote, "HEAD")
    if not has_head or git("rev-parse", "HEAD^{tree}") != tree:
        account = json.loads(run("gh", "api", "user", capture=True))
        login = account["login"]
        email = f"{account['id']}+{login}@users.noreply.github.com"
        git("-c", f"user.name={login}", "-c", f"user.email={email}",
            "commit", "-m", "TerraCore " + tag)
    head = git("rev-parse", "HEAD")
    git("push", URL, "HEAD:refs/heads/main")
    opts = ["--repo", REPO]
    tags = git("ls-remote", URL, "refs/tags/" + tag)
    if tags:
        if tags.split()[0] != head:
            raise RuntimeError("Bu etiket farklı bir sürüme ait.")
        print("Sürüm zaten mevcut", tag)
        return
    drafts = json.loads(run("gh","release","list",*opts,"--json","tagName,isDraft",capture=True))
    if not any(d["tagName"] == tag and d["isDraft"] for d in drafts):
        run("gh","release","create",tag,*opts,"--target",head,"--draft","--title","TerraCore • Muson ve Akım "+tag,"-F",NOTES)
    run("gh","release","upload",tag,EXE,ARCHIVE,*opts,"--clobber")
    run("gh","release","edit",tag,*opts,"--draft=false","--latest","-F",NOTES)
    print("https://github.com/" + REPO + "/releases/tag/" + tag)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--kontrol", action="store_true")
    args = parser.parse_args()
    for tool in ["cmake","ctest","git"] + ([] if args.kontrol else ["gh"]):
        if not shutil.which(tool):
            raise RuntimeError(tool + " bulunamadı.")
    for name in list(os.environ):
        if name.startswith("RELAY_"):
            del os.environ[name]
    run("cmake","-S",".","-B","build/game","-G","Ninja","-DCMAKE_BUILD_TYPE=Release","-DBUILD_TESTING=ON")
    run("cmake","--build","build/game","-j","6")
    run("powershell","-NoProfile","-File","tools/Build-Tarif.ps1")
    run("ctest","--test-dir","build/game","--output-on-failure","--no-tests=error")
    tree, tag = prepare()
    if args.kontrol:
        print("Yerel kontrol tamamlandı. GitHub değişmedi.")
    else:
        publish(tree, tag)


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError, ValueError) as error:
        sys.exit("TerraCore yayın hatası — " + str(error))
