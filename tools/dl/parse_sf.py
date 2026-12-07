import re, sys, pathlib
h = pathlib.Path(r"E:\QwenPaw Documents\InkClock\tools\dl\sf.html").read_text(encoding="utf-8", errors="replace")
names = sorted(set(re.findall(r'cppcheck-2\.22\.0[^"\'<>\s]*\.(?:zip|msi|tar\.gz)', h)))
for n in names[:40]:
    print(n)
print("total", len(names), "| html bytes", len(h))
