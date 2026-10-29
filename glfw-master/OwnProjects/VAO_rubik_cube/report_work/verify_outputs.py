from pathlib import Path
from zipfile import ZipFile

root = Path(__file__).resolve().parent.parent
md_path = root / "Informe_VAO_Rubik_Cube.md"
docx_path = root / "Informe_VAO_Rubik_Cube.docx"

assert md_path.is_file() and md_path.stat().st_size > 10_000
assert docx_path.is_file() and docx_path.stat().st_size > 50_000

md = md_path.read_text(encoding="utf-8")
assert md.count("```mermaid") == 3
assert md.count("```") % 2 == 0
assert "## 8. Conclusión" in md
assert "24 vértices" in md and "84 índices" in md
assert "TODO" not in md and "placeholder" not in md.lower()

with ZipFile(docx_path) as docx:
    assert docx.testzip() is None
    names = docx.namelist()
    media = [name for name in names if name.startswith("word/media/") and not name.endswith("/")]
    assert len(media) == 3
    document = docx.read("word/document.xml").decode("utf-8")
    assert "Estructura de datos" in document
    assert "u_mvp" in document and "u_color" in document
    assert "TODO" not in document

print(f"Markdown correcto: {md_path.stat().st_size:,} bytes; 3 diagramas Mermaid")
print(f"Word correcto: {docx_path.stat().st_size:,} bytes; 3 diagramas incorporados")
print("Comprobación final superada")
