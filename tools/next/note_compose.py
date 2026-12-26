"""Generate offline candidates for both the native keyboard and PC draft page."""
import json
from pathlib import Path

from pypinyin import Style, pinyin

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / "build/next/note-compose.html"
# Frequently used characters first. No private notes or reading data as training text.
COMMON = "我的是了在有和到去看书还买给打回取明天今早午晚上下班做饭洗衣服水电费图馆开关放查时间准备资料整理工作计划与笔记练字学习读运动散步跑快递提醒家人吃喝电话邮件写作去医院复习日用品报销预约打印收拾行李分钟小时点接孩子"
PHRASES = """读书 散步 练字 学习 运动 整理 写作 喝水 浇水 开会 做饭 明天 明早 今天 今晚 上午 下午 晚上
快递 取快递 图书馆 查资料 开放 时间 准备 资料 笔记 打电话 回电话 还书 买菜 复习 预约 分钟 小时
打印 文件 作业 邮件 练习 跑步 整理笔记 休息 阅读 明天早上 明天下午 工作 计划 收拾 行李 旅行 出发""".split()


def dictionary():
    table = {}

    def add(key, text):
        if not key.isascii() or not key.isalpha() or not key.islower():
            return
        values = table.setdefault(key, [])
        if text not in values:
            values.append(text)

    for phrase in PHRASES:
        add("".join(row[0] for row in pinyin(phrase, style=Style.NORMAL)), phrase)
    # Use the two Han character blocks of GB 2312. Include alternate pronunciations.
    repertoire = bytes(b for hi in range(0xb0, 0xf8) for lo in range(0xa1, 0xff)
                       for b in (hi, lo)).decode("gb2312", errors="ignore")
    assert len(set(repertoire)) == 6763
    for ch in dict.fromkeys(COMMON + repertoire):
        for key in pinyin(ch, style=Style.NORMAL, heteronym=True)[0]:
            add(key, ch)
    # Offer completions in otherwise empty slots, never displace an exact syllable.
    exact = set(table)
    for key, words in list(table.items()):
        for word in words:
            if len(word)>1:
                for size in range(1,len(key)):
                    if key[:size] not in exact:
                        add(key[:size],word)
    return table


def native_table(dest):
    """Emit the same ordered choices as the offline preview, with no runtime IME."""
    table = dictionary()
    entries, groups, chars = [], [], set()
    for key, words in sorted(table.items()):
        assert len(key)<=16 and all(1<=len(word)<=4 for word in words)
        groups.append(f'    {{"{key}",{len(entries)},{len(words)}}},')
        for word in words:
            assert all(0x4e00<=ord(ch)<=0x9fff for ch in word)
            entries.append(f'L"{word}"')
            chars.update(word)
    assert len(entries)<65536 and len(chars)==6763
    source = ["/* Generated offline with pypinyin. No personal data. */",
              "static const wchar_t spell_words[][5]={", ",".join(entries), "};",
              "static const Spelling spell_groups[]={", *groups, "};"]
    (dest/"note_words.h").write_text("\n".join(source)+"\n", encoding="utf-8")
    return chars


def build():
    table = dictionary()
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
    assert template.count("/*LEXICON*/") == 1
    data = json.dumps(table, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    OUT.parent.mkdir(exist_ok=True, parents=True)
    OUT.write_text(template.replace("/*LEXICON*/", data), encoding="utf-8")
    chars = {word for group in table.values() for word in group if len(word)==1}
    print(f"{len(chars)} characters, {len(PHRASES)} phrases, {len(table)} spellings, {OUT.stat().st_size} bytes")


if __name__ == "__main__":
    build()
