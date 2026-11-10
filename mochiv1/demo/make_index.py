"""
make_index.py - write site/index.html from landing.html.

landing.html is written as page content only (that's what the private Claude
link expects; it adds the <html> wrapper itself). For the folder version, this
adds the wrapper so the page opens the same way from any web host.
"""
import pathlib
HERE = pathlib.Path(__file__).resolve().parent
body = (HERE / "landing.html").read_text()
page = ('<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">\n'
        '<style>body{margin:0}</style>\n</head>\n<body>\n' + body + '\n</body>\n</html>\n')
(HERE / "site").mkdir(exist_ok=True)
(HERE / "site" / "index.html").write_text(page)
print("wrote site/index.html")
