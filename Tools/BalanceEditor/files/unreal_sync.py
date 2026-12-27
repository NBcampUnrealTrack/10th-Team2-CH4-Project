"""언리얼 에셋 <-> CSV 동기화. BalanceEditor.ps1이 실행하고, 에디터 Output Log에서도 쓸 수 있다.

    py "<이 파일 경로>" apply

모드: init(내보내고 테이블에 CSV 연결), export, export-force, apply, apply-force
"""
import csv
import hashlib
import io
import json
import os
import re
import struct
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(os.path.dirname(HERE), "data")  # 데이터 에셋 CSV
SCHEMA = os.path.join(HERE, "schema.json")
PROJECT = os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
NA = "#N/A"  # 그 에셋에는 없는 칸(배열 길이가 다를 때)
Tables = unreal.DataTableFunctionLibrary
Assets = unreal.EditorAssetLibrary
messages = []


class SyncError(Exception):
    pass


def say(level, text):
    messages.append({"level": level, "text": text})
    {"error": unreal.log_error, "warn": unreal.log_warning}.get(level, unreal.log)("[BalanceEditor] " + text)


# ---------- 타입 ----------

PROP = re.compile(r"^- ``(\w+)`` \((.+?)\):\s+\[(Read-Write|Read-Only|Write-Only)\][ \t]*(.*(?:\n(?!- ``|\n|\*\*).*)*)", re.M)
_props = {}


def properties(cls):
    """파이썬 클래스 문서에서 속성 이름, 타입, 주석을 읽는다."""
    if cls not in _props:
        found = {}
        for base in reversed(cls.__mro__):
            for name, kind, access, tip in PROP.findall(base.__dict__.get("__doc__") or ""):
                found[name] = (kind, access != "Read-Write", " ".join(tip.split()))
        _props[cls] = found
    return _props[cls]


def column_type(kind):
    if kind in ("float", "double"):
        return {"type": kind}
    if re.fullmatch(r"u?int\d*", kind):
        return {"type": "int"}
    if kind == "bool":
        return {"type": "bool"}
    if kind in ("Name", "Text", "str"):
        return {"type": "text"}
    cls = getattr(unreal, kind, None)
    if isinstance(cls, type) and issubclass(cls, unreal.EnumBase):
        return {"type": "enum", "enum": kind, "options": [e.name for e in cls]}
    return None


def float_text(value, single):
    """값이 그대로 돌아오는 가장 짧은 표기."""
    value = float(value)
    if not single:
        text = repr(value)
    else:
        packed = struct.pack("<f", value)
        text = repr(next(v for v in (float("%.*g" % (p, value)) for p in range(1, 18)) if struct.pack("<f", v) == packed))
    return text[:-2] if text.endswith(".0") else text


def squash(name):
    return re.sub(r"[\W_]", "", name).lower()


NUMBER = re.compile(r"(?<![\w.])[-+]?\d+(?:\.\d+)?(?![\w.])")
LOCTEXT = re.compile(r'^NSLOCTEXT\("(?:[^"\\]|\\.)*",\s*"(?:[^"\\]|\\.)*",\s*"((?:[^"\\]|\\.)*)"\)$', re.S)


def canon(text, column):
    """같은 값이면 같은 문자열이 되게 한다."""
    kind = column["type"]
    try:
        if kind in ("float", "double", "number"):
            return float_text(float(text), kind == "float")
        if kind == "int":
            return str(int(text))
    except (ValueError, OverflowError, struct.error, StopIteration):
        return text
    if kind == "bool":
        return "True" if text.strip().lower() in ("true", "1") else "False" if text.strip().lower() in ("false", "0", "") else text
    if kind == "enum":
        return squash(text.split("::")[-1])
    if kind == "raw":  # 구조체·배열 글에서 따옴표 밖의 숫자 표기와 공백 차이를 무시한다
        parts = re.split(r'("(?:[^"\\]|\\.)*")', text)
        return "".join(p if i % 2 else re.sub(r"\s+", "", NUMBER.sub(lambda m: float_text(float(m.group()), False), p)) for i, p in enumerate(parts))
    if kind == "text":
        localized = LOCTEXT.match(text)
        if localized:  # 번역 키는 언리얼이 다시 만들 수 있으므로 글만 비교한다
            text = json.loads('"%s"' % localized.group(1).replace("\\'", "'"), strict=False)
    return text.replace("\r\n", "\n")


def problem(text, column):
    kind = column["type"]
    try:
        if kind in ("float", "double", "number"):
            if not abs(float(text)) < (3.4e38 if kind == "float" else 1.7e308):
                return "숫자 범위를 벗어남"
        elif kind == "int":
            int(text)
    except ValueError:
        return "정수가 아님" if kind == "int" else "숫자가 아님"
    if kind == "bool" and canon(text, column) not in ("True", "False"):
        return "True/False가 아님"
    if kind == "enum" and column.get("options") and canon(text, column) not in [squash(o) for o in column["options"]]:
        return "없는 선택지"
    return None


# ---------- CSV ----------

def parse(text):
    return [row for row in csv.reader(io.StringIO(text.lstrip("\ufeff"), newline="")) if any(row)]


def read_csv(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        return parse(f.read())


def write_csv(path, rows):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    out = io.StringIO(newline="")
    csv.writer(out, lineterminator="\r\n").writerows(rows)
    with open(path, "w", encoding="utf-8-sig", newline="") as f:  # 엑셀에서 한글이 깨지지 않게 BOM을 붙인다
        f.write(out.getvalue())


def digest(rows, columns):
    """행 순서와 값이 같으면 같다. 열 순서와 숫자 표기 차이는 무시한다."""
    names = rows[0][1:]
    order = sorted(range(len(names)), key=lambda i: names[i])
    data = [[names[i] for i in order]]
    for row in rows[1:]:
        cells = row[1:] + [""] * (len(names) - len(row) + 1)
        data.append([row[0]] + [canon(cells[i], columns.get(names[i], {"type": "text"})) for i in order])
    return hashlib.sha1(json.dumps(data, ensure_ascii=False).encode("utf-8")).hexdigest()


def differences(old, new, columns, limit=8):
    def cells(rows):
        return {(r[0], c): v for r in rows[1:] for c, v in zip(rows[0][1:], r[1:])}
    a, b = cells(old), cells(new)
    found = []
    for key in list(a) + [k for k in b if k not in a]:
        column = columns.get(key[1], {"type": "text"})
        if key not in a or key not in b or canon(a[key], column) != canon(b[key], column):
            shown = [canon(c[key], column) if key in c and column["type"] == "text" else c.get(key, "없음") for c in (a, b)]
            found.append("%s.%s: %s → %s" % (key[0].split("/")[-1], key[1], *shown))
    return "; ".join(found[:limit]) + (" 외 %d개" % (len(found) - limit) if len(found) > limit else "")


def project_relative(path):
    full = os.path.normpath(os.path.abspath(path))
    if not os.path.normcase(full).startswith(os.path.normcase(PROJECT) + os.sep):
        return None
    return os.path.relpath(full, PROJECT).replace("\\", "/")


# ---------- 데이터 테이블 ----------

class TableGroup:
    kind = "table"

    def __init__(self, table):
        self.path = table.get_path_name().split(".")[0]
        self.id = self.path
        self.title = self.path.split("/")[-1]
        self.skipped = []
        disk = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
        if not self.path.startswith("/Game/"):
            raise SyncError("%s: /Game 아래 테이블만 지원합니다." % self.path)
        source = self.source()
        linked = project_relative(source) if source and source.lower().endswith(".csv") else None
        self.csv = linked or project_relative(os.path.join(disk, self.path[len("/Game/"):] + ".csv"))
        self.row_struct = table.get_editor_property("row_struct")

    def table(self):
        return unreal.load_asset(self.path)  # 다시 가져오면 객체가 바뀌므로 매번 읽는다

    def source(self):
        data = self.table().get_editor_property("asset_import_data")
        return data.get_first_filename() if data else ""

    def read(self):
        table = self.table()
        rows = parse(Tables.export_data_table_to_csv_string(table))
        if not rows:
            raise SyncError("%s: 테이블을 읽지 못했습니다." % self.path)
        values = json.loads(Tables.export_data_table_to_json_string(table) or "[]")
        cls = getattr(unreal, self.row_struct.get_name(), None) if self.row_struct else None
        known = {squash(n): v for n, v in properties(cls).items()} if isinstance(cls, type) else {}
        columns = {}
        for index, name in enumerate(rows[0][1:], 1):
            info = known.get(squash(name)) or (known.get(squash(name[1:])) if name[:1] == "b" else None)
            column = column_type(info[0]) if info else None
            if not column and info:
                other = getattr(unreal, info[0], None)
                is_object = isinstance(other, type) and issubclass(other, unreal.Object)
                column = {"type": "reference", "readonly": True} if is_object else {"type": "raw"}
            if not column:  # 블루프린트 구조체처럼 타입 문서가 없으면 값으로 추정한다
                samples = [v[name] for v in values if name in v]
                numeric = samples and all(isinstance(s, (int, float)) and not isinstance(s, bool) for s in samples)
                logical = samples and all(isinstance(s, bool) for s in samples)
                column = {"type": "number" if numeric else "bool" if logical else "raw"}
            if info and info[2]:
                column["tip"] = info[2]
            if column["type"] == "enum":  # CSV에는 C++ 이름이 필요하다. 쓰인 이름을 우선하고 나머지는 LIGHT_ARMOR → LightArmor로 추정한다
                used = {squash(row[index]): row[index] for row in rows[1:]}
                column["options"] = [used.get(squash(o)) or "".join(w.capitalize() for w in o.split("_")) for o in column["options"]]
            columns[name] = column
            # CSV 내보내기는 소수 6자리에서 잘리므로 JSON의 원래 값을 쓴다
            if column["type"] in ("float", "double", "number"):
                for row, value in zip(rows[1:], values):
                    if isinstance(value.get(name), (int, float)):
                        row[index] = float_text(value[name], column["type"] == "float")
        return rows, columns

    def validate(self, rows, columns):
        errors = []
        missing = set(columns) - set(rows[0][1:])
        extra = set(rows[0][1:]) - set(columns)
        if missing or extra or len(set(rows[0])) != len(rows[0]):
            errors.append("열이 테이블과 다름 (없음: %s / 모르는 열: %s)" % (", ".join(sorted(missing)) or "-", ", ".join(sorted(extra)) or "-"))
        names = [r[0].strip().lower() for r in rows[1:]]
        if "" in names or len(set(names)) != len(names):
            errors.append("행 이름이 비었거나 겹침")
        return errors

    def write(self, rows, before, columns):
        path = os.path.join(PROJECT, self.csv)
        ok = Tables.fill_data_table_from_csv_file(self.table(), path.replace("\\", "/"), self.row_struct)
        after, _ = self.read()
        if not ok or digest(after, columns) != digest(rows, columns):
            Tables.fill_data_table_from_csv_string(self.table(), to_text(before), self.row_struct)
            raise SyncError("넣은 값과 테이블 값이 달라 되돌렸습니다: " + differences(rows, after, columns))
        self.save()

    def link(self):
        """에디터의 Reimport가 이 CSV를 읽게 한다."""
        path = os.path.join(PROJECT, self.csv)
        source = self.source()
        if source and os.path.normcase(os.path.abspath(source)) == os.path.normcase(os.path.abspath(path)):
            return
        before, columns = self.read()
        if digest(read_csv(path), columns) == digest(before, columns):
            self.write(read_csv(path), before, columns)
            say("info", "%s: %s 연결" % (self.title, self.csv))

    def save(self):
        if not Assets.save_loaded_asset(self.table(), False):
            raise SyncError("에셋을 저장하지 못했습니다(읽기 전용이거나 다른 프로그램이 사용 중).")


def to_text(rows):
    out = io.StringIO(newline="")
    csv.writer(out, lineterminator="\r\n").writerows(rows)
    return out.getvalue()


# ---------- 데이터 에셋 ----------

STEP = re.compile(r"(\w+)|\[(\d+)\]")


class AssetGroup:
    kind = "assets"

    def __init__(self, title, assets):
        self.paths = [a.get_path_name().split(".")[0] for a in assets]
        self.id = "assets:" + title
        self.title = title
        self.skipped = []
        self.csv = project_relative(os.path.join(DATA, re.sub(r'[\\/:*?"<>|\s]+', "_", title) + ".csv"))

    def flatten(self, owner, prefix, out, columns, skipped, depth=0):
        for name, (kind, readonly, tip) in properties(type(owner)).items():
            path = prefix + name
            if path == "native_class":
                continue
            try:
                value = owner.get_editor_property(name)
            except Exception:
                skipped.add(path)
                continue
            self.emit(path, value, kind, readonly, tip, out, columns, skipped, depth)

    def emit(self, path, value, kind, readonly, tip, out, columns, skipped, depth):
        column = column_type(kind)
        if column:
            if kind in ("float", "double"):
                text = float_text(value, kind == "float")
            elif column["type"] == "enum":
                text = value.name
            else:
                text = str(value)
            out[path] = text
            if tip:
                column["tip"] = tip
            if readonly:
                column["readonly"] = True
            columns.setdefault(path, column)
        elif isinstance(value, unreal.StructBase) and properties(type(value)) and depth < 6:
            self.flatten(value, path + ".", out, columns, skipped, depth + 1)
        elif isinstance(value, unreal.Array) and depth < 6:
            inner = re.fullmatch(r"Array\[(.+)\]", kind)
            for index, item in enumerate(value):
                self.emit("%s[%d]" % (path, index), item, inner.group(1) if inner else "", readonly, tip, out, columns, skipped, depth + 1)
        else:
            skipped.add(re.sub(r"\[\d+\]", "[]", path))

    def read(self):
        flat, columns, skipped = [], {}, set()
        for path in self.paths:
            out = {}
            self.flatten(unreal.load_asset(path), "", out, columns, skipped)
            flat.append((path, out))
        self.skipped = sorted(skipped)
        names = self.ordered(columns)
        rows = [["Asset"] + names] + [[path] + [out.get(n, NA) for n in names] for path, out in flat]
        return rows, {n: columns[n] for n in names}

    @staticmethod
    def ordered(columns):
        """phases[0], phases[1]처럼 같은 배열 칸이 모이게 한다."""
        first = {}
        for index, name in enumerate(columns):
            first.setdefault(re.split(r"[.\[]", name)[0], index)
        return sorted(columns, key=lambda n: (first[re.split(r"[.\[]", n)[0]], [int(p) if p.isdigit() else -1 for p in re.findall(r"\[(\d+)\]", n)]))

    def validate(self, rows, columns):
        errors = []
        if set(rows[0][1:]) != set(columns):
            errors.append("열이 에셋과 다름(배열 길이나 C++ 필드가 바뀌었으면 다시 가져오기 필요)")
        if sorted(r[0] for r in rows[1:]) != sorted(self.paths):
            errors.append("에셋 목록이 다름")
        return errors

    def write(self, rows, before, columns):
        old = {r[0]: dict(zip(before[0][1:], r[1:])) for r in before[1:]}
        with unreal.ScopedEditorTransaction("BalanceEditor"):
            for row in rows[1:]:
                changed = [(n, v) for n, v in zip(rows[0][1:], row[1:]) if canon(v, columns[n]) != canon(old[row[0]][n], columns[n])]
                if not changed:
                    continue
                asset = unreal.load_asset(row[0])
                try:
                    self.set_all(asset, changed, columns)
                    after = {}
                    self.flatten(asset, "", after, {}, set())
                    wrong = [n for n, v in changed if canon(after.get(n, NA), columns[n]) != canon(v, columns[n])]
                    if wrong:
                        raise SyncError("값이 그대로 들어가지 않음: " + ", ".join(wrong))
                except Exception as error:
                    self.set_all(asset, [(n, old[row[0]][n]) for n, _ in changed], columns)
                    raise SyncError("%s 되돌림: %s" % (row[0].split("/")[-1], error))
                if not Assets.save_loaded_asset(asset, False):
                    raise SyncError("%s 저장 실패(읽기 전용이거나 다른 프로그램이 사용 중)" % row[0])

    def set_all(self, asset, changed, columns):
        for name, text in changed:
            steps = [m.group(1) or int(m.group(2)) for m in STEP.finditer(name)]
            self.assign(asset, steps, self.value(text, columns[name]))

    @staticmethod
    def value(text, column):
        kind = column["type"]
        if kind in ("float", "double"):
            return float(text)
        if kind == "int":
            return int(text)
        if kind == "bool":
            return canon(text, column) == "True"
        if kind == "enum":
            return next(e for e in getattr(unreal, column["enum"]) if squash(e.name) == canon(text, column))
        return text

    def assign(self, owner, steps, value):
        """구조체와 배열은 복사본으로 오므로 고친 뒤 부모에 다시 넣는다."""
        step, rest = steps[0], steps[1:]
        if rest:
            child = owner[step] if isinstance(step, int) else owner.get_editor_property(step)
            self.assign(child, rest, value)
            value = child
        if isinstance(step, int):
            owner[step] = value
        else:
            owner.set_editor_property(step, value)

    def link(self):
        pass


# ---------- 설정 → 그룹 ----------

def find_assets(target):
    if "assets" in target:
        found = [unreal.load_asset(p) for p in target["assets"]]
        if None in found:
            raise SyncError("에셋을 찾지 못했습니다: " + target["assets"][found.index(None)])
        return found
    name = target.get("class")
    if not name:
        raise SyncError("folder에는 class도 적어야 합니다: " + target["folder"])
    cls = unreal.load_object(None, name) if "/" in name else getattr(unreal, name, None) and getattr(unreal, name).static_class()
    if not cls:
        raise SyncError("클래스를 찾지 못했습니다: " + name)
    package, short = cls.get_path_name().rsplit(".", 1)
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([target["folder"]], True)
    found = registry.get_assets(unreal.ARFilter(
        package_paths=[target["folder"]], recursive_paths=True, recursive_classes=True,
        class_paths=[unreal.TopLevelAssetPath(package, short)]))
    return [a.get_asset() for a in sorted(found, key=lambda a: str(a.package_name))]


def leaf_tables(table):
    if not isinstance(table, unreal.CompositeDataTable):
        return [table]
    leaves = []
    for parent in table.get_editor_property("parent_tables"):
        if parent:
            leaves += leaf_tables(parent)
    return leaves


def build(config):
    groups, views = {}, []
    for target in config["targets"]:
        view = {"title": target.get("title"), "kind": "table", "groups": [], "fields": target.get("fields", {})}
        try:
            asset = unreal.load_asset(target["asset"]) if "asset" in target else None
            if "asset" in target and not asset:
                raise SyncError("에셋을 찾지 못했습니다: " + target["asset"])
            if isinstance(asset, unreal.DataTable):
                view["title"] = view["title"] or asset.get_name()
                if isinstance(asset, unreal.CompositeDataTable):
                    view["kind"] = "composite"
                    view["asset"] = target["asset"]
                made = [TableGroup(t) for t in leaf_tables(asset)]
            else:
                found = [asset] if asset else find_assets(target)
                if not found:
                    raise SyncError("조건에 맞는 에셋이 없습니다: %s" % target.get("folder"))
                if not all(isinstance(a, unreal.DataAsset) for a in found):
                    raise SyncError("데이터 테이블이나 데이터 에셋이 아닙니다: %s" % found[0].get_path_name())
                view["title"] = view["title"] or target.get("class") or found[0].get_name()
                view["kind"] = "assets"
                made = [AssetGroup(view["title"], found)]
            for group in made:
                if group.kind == "assets" and group.id in groups:
                    raise SyncError("제목이 겹칩니다: " + group.title)
                groups.setdefault(group.id, group)
                view["groups"].append(group.id)
            views.append(view)
        except SyncError as error:
            say("error", str(error))
    return groups, views


# ---------- 동기화 ----------

def sync(mode):
    with open(os.path.join(HERE, "config.json"), encoding="utf-8-sig") as f:
        config = json.load(f)
    old = {}
    if os.path.exists(SCHEMA):
        with open(SCHEMA, encoding="utf-8") as f:
            old = {g["id"]: g for g in json.load(f)["groups"]}
    groups, views = build(config)
    force = mode.endswith("-force")
    described = []
    for group in groups.values():
        rows, columns = group.read()
        path = os.path.join(PROJECT, group.csv)
        now, base = digest(rows, columns), old.get(group.id, {}).get("base")
        try:
            if mode.startswith("apply"):
                base = apply(group, path, rows, columns, now, base, force)
                rows, columns = group.read()
            else:
                base = export(group, path, rows, columns, now, base, force)
                if mode == "init":
                    group.link()
        except (SyncError, OSError, UnicodeDecodeError) as error:
            say("error", "%s: %s" % (group.title, error))
        described.append({"id": group.id, "title": group.title, "kind": group.kind, "csv": group.csv,
                          "columns": columns, "skipped": group.skipped, "base": base})
    with open(SCHEMA, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"title": config.get("title", "밸런스 편집기"), "fields": config.get("fields", {}),
                   "views": views, "groups": described}, f, ensure_ascii=False, indent=1)


def export(group, path, rows, columns, now, base, force):
    if os.path.exists(path) and not force:
        kept = read_csv(path)
        mine = digest(kept, columns) if kept else None
        if mine == now:
            return now
        if kept and mine != base:
            reason = "CSV에 아직 반영하지 않은 값이 있어" if base else "원래 있던 CSV가 언리얼 값과 달라"
            say("warn", "%s: %s 덮어쓰지 않았습니다. (CSV → 언리얼) %s" % (group.title, reason, differences(kept, rows, columns)))
            return base
    write_csv(path, rows)
    say("info", "%s: 언리얼 값을 CSV로 가져왔습니다." % group.title)
    return now


def apply(group, path, rows, columns, now, base, force):
    if not os.path.exists(path):
        raise SyncError("CSV가 없습니다: " + group.csv)
    wanted = read_csv(path)
    if not wanted:
        raise SyncError("CSV가 비어 있습니다.")
    mine = digest(wanted, columns)
    if mine == base and now != base:  # CSV는 그대로고 언리얼만 바뀌었으면 옛 값으로 되돌리지 않는다
        return export(group, path, rows, columns, now, base, False)
    if now != base and mine != now and not force:
        say("conflict", "%s: 마지막으로 맞춘 뒤 언리얼 쪽 값도 바뀌었습니다. (언리얼 → CSV) %s" % (group.title, differences(rows, wanted, columns)))
        return base
    errors = group.validate(wanted, columns)
    if not errors:
        current = {r[0]: dict(zip(rows[0][1:], r[1:])) for r in rows[1:]}
        width = len(wanted[0])
        for row in wanted[1:]:
            if len(row) != width:
                errors.append("%s: 칸 수가 다름" % row[0])
                continue
            for name, text in zip(wanted[0][1:], row[1:]):
                was = current.get(row[0], {}).get(name)
                if was is not None and canon(was, columns[name]) == canon(text, columns[name]):
                    continue
                if NA in (was, text) and group.kind == "assets":
                    errors.append("%s.%s: 이 에셋에 없는 칸" % (row[0].split("/")[-1], name))
                elif columns[name].get("readonly") and was is not None:
                    errors.append("%s.%s: 읽기 전용" % (row[0].split("/")[-1], name))
                else:
                    issue = problem(text, columns[name])
                    if issue:
                        errors.append("%s.%s: %s (%s)" % (row[0].split("/")[-1], name, issue, text))
    if errors:
        raise SyncError("; ".join(errors[:8]))
    if mine == now:
        return now
    change = differences(rows, wanted, columns)
    group.write(wanted, rows, columns)
    say("done", "%s 반영: %s" % (group.title, change))
    return digest(wanted, columns)


def main():
    mode = os.environ.get("BALANCE_MODE") or (sys.argv[1] if len(sys.argv) > 1 else "export")
    try:
        if mode not in ("init", "export", "export-force", "apply", "apply-force"):
            raise SyncError("모르는 모드: " + mode)
        sync(mode)
    except Exception as error:  # 결과 파일은 어떤 경우에도 남긴다
        say("error", "%s: %s" % (type(error).__name__, error))
    result = os.environ.get("BALANCE_RESULT")
    if result:
        with open(result, "w", encoding="utf-8") as f:
            json.dump(messages, f, ensure_ascii=False)
    elif not messages:
        unreal.log("[BalanceEditor] 바뀐 값이 없습니다.")


main()
