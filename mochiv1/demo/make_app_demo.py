"""
make_app_demo.py - export the parent app as a website for the demo (pretend Mochis).

Expo writes absolute paths (/_expo/..., /assets/...), which only work at the root
of a web address. This rewrites them as relative paths, so the demo works from any
folder or link.

    python3 demo/make_app_demo.py        (run from mochiv1)
"""
import pathlib, re, shutil, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
APP = HERE.parent / "app"
OUT = HERE / "site" / "app"

if OUT.exists():
    shutil.rmtree(OUT)
subprocess.run(["npx", "expo", "export", "--platform", "web", "--output-dir", str(OUT)],
               cwd=APP, check=True, env={**__import__("os").environ, "CI": "1"})

index = OUT / "index.html"
html = index.read_text()
html = html.replace('src="/_expo/', 'src="./_expo/').replace('href="/favicon.ico"', 'href="./favicon.ico"')
index.write_text(html)

for js in (OUT / "_expo").rglob("*.js"):
    text = js.read_text()
    js.write_text(re.sub(r'"/assets/', '"./assets/', text))

(OUT / "metadata.json").unlink(missing_ok=True)
leftover = [p for p in OUT.rglob("*") if p.is_file() and p.suffix in (".html", ".js") and '"/_expo/' in p.read_text()]
if leftover:
    sys.exit(f"absolute paths left in: {leftover}")
print("app demo written to", OUT)
