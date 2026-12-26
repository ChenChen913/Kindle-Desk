"""Check our own unencrypted dual-format book and render its actual KF8 markup."""
import hashlib
import struct
import sys
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET
from playwright.sync_api import sync_playwright
from guide import PAGES, ROOT, OUT, TITLE, CHAPTERS, image_path

tools=ROOT/"build"
from mobi.kindleunpack import unpackBook

book=OUT/"guide.mobi"
# A successful build must not pair a new illustrated book with stale help text.
def check_text_guide():
    expected=["\n".join([title,*body]) for title,_,*body in PAGES]
    raw=(OUT/"help-v1.dat").read_bytes()
    chars=["\n"]+sorted(set("".join(expected))-{"\n"})
    header=struct.Struct(f"<8s{102+len(expected)+2}I")
    magic,count,*offsets=header.unpack_from(raw)
    assert magic==b"DSHELP01" and count==len(chars)-1 and offsets[:103]==[0]*103
    offsets=offsets[102:]
    assert len(raw)==header.size+offsets[-1]*2+count*2116
    for a,b,text in zip(offsets,offsets[1:],expected):
        codes=struct.unpack_from(f"<{b-a}H",raw,header.size+2*a)
        assert "".join(chars[n&0x3fff] for n in codes)==text,"重新生成独立文字速查"

check_text_guide()
proofs=OUT/"guide-proofs"
proofs.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=tools) as temp:
    unpackBook(str(book),temp)
    base=Path(temp)/"mobi8/OEBPS"
    opf=(base/"content.opf").read_text(encoding="utf8")
    assert TITLE in opf and 'name="orientation-lock" content="none"' in opf
    assert 'name="cover"' in opf
    assert len(list((base/"Images").glob("cover*.jpeg")))==1
    thumbs=list((Path(temp)/"mobi7/Images").glob("image*.jpeg"))
    assert len(thumbs)==1 and thumbs[0].name in opf
    assert thumbs[0].read_bytes().startswith(b"\xff\xd8")
    parts=sorted((base/"Text").glob("*.xhtml"))
    assert len(parts)==len(PAGES)+len(CHAPTERS)+2
    ncx=ET.parse(base/"toc.ncx")
    parents=ncx.findall("./{*}navMap/{*}navPoint")
    assert len(parents)==len(CHAPTERS)
    index=ET.parse(parts[1])
    assert index.find(".//*[@id='toc']") is not None
    toc=parts[1].name+"#toc"
    assert ET.parse(parts[0]).find(".//{*}a").get("href")==toc
    assert index.find(".//{*}h1").text==TITLE=="使用指南"
    assert ET.fromstring(opf).find(".//{*}title").text==TITLE
    nav=index.findall(".//{*}a")
    assert len(nav)==len(CHAPTERS)
    ids=["cover","index"]
    html_routes=[]

    def check_link(link,point,name,hint,number,ncx_label,back_label="总目录",back_href=toc):
        href=link.get("href")
        target,anchor=href.split("#")
        part=parts[len(ids)]
        tree=ET.parse(part)
        assert part.name==target and tree.find(f".//*[@id='{anchor}']") is not None
        assert int(point.get("playOrder"))==len(ids)-1
        assert point.find("./{*}content").get("src")=="Text/"+href
        assert point.find("./{*}navLabel/{*}text").text==ncx_label
        assert [child.text for child in link]==[f"{number:02}",name,hint]
        back,=tree.findall(".//{*}h1/{*}a")
        assert back.text==back_label and back.get("href")==back_href
        return tree

    for g,((module,hint,lead,topics),row,parent) in enumerate(zip(CHAPTERS,nav,parents),1):
        chapter=check_link(row,parent,module,hint,g,f"{g:02}　{module}")
        ids.append(f"m{g}")
        assert chapter.find(".//{*}p").text==lead
        local=chapter.findall(".//{*}div/{*}a")
        points=parent.findall("./{*}navPoint")
        assert len(local)==len(points)==len(topics)
        for j,((i,name,note,key,*paragraphs),link,point) in enumerate(zip(topics,local,points),1):
            tree=check_link(link,point,name,note,j,f"{g}.{j}　{name}","本章目录",row.get("href"))
            ids.append(f"s{i}")
            html_routes.append((g,i))
            assert name in "".join(tree.find(".//{*}h1").itertext())
            assert ["".join(p.itertext()) for p in tree.findall(".//{*}p")]==paragraphs
            shot,=tree.findall(".//{*}img")
            source=(parts[0].parent/shot.get("src")).resolve()
            assert source.is_file() and base in source.parents
            assert source.read_bytes()==image_path(key).read_bytes(),key

    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True)
        page=browser.new_page(offline=True)
        failures=[]
        for kind,w,h in [('portrait',466,622),('wide',647,452)]:
            page.set_viewport_size({"width":w,"height":h})
            heights={}
            for slug,part in zip(ids,parts):
                page.goto(part.as_uri())
                assert page.evaluate("Array.from(document.images).every(im=>im.complete && im.naturalWidth>100)"),slug
                if slug=="cover":
                    continue
                for font in (16,27,20):
                    metrics=page.evaluate("""font=>{
                        document.body.style.fontSize=font+'px';
                        const rects=sel=>Array.from(document.querySelectorAll(sel),a=>a.getBoundingClientRect());
                        const items=rects('h1,.shot img,.scene img,.links a');
                        // Float-aware ink bounds. The paragraph's block box includes the image.
                        for (const p of document.querySelectorAll('p')) {
                            const walker=document.createTreeWalker(p,NodeFilter.SHOW_TEXT);
                            while (walker.nextNode()) {
                                const r=document.createRange();
                                r.selectNodeContents(walker.currentNode);
                                items.push(...r.getClientRects());
                            }
                        }
                        const overlap=items.some((a,i)=>items.slice(i+1).some(
                            b=>a.left<b.right-1 && a.right>b.left+1 && a.top<b.bottom-1 && a.bottom>b.top+1));
                        const title=rects('h1')[0];
                        const labels=rects('h1 a,.links a');
                        const single=document.querySelectorAll('.topic,.links strong,.links span');
                        const wrapped=Array.from(single).filter(e=>
                            e.getBoundingClientRect().height>1.25*parseFloat(getComputedStyle(e).lineHeight));
                        const ok=!wrapped.length && labels.every(r=>r.width>0 && r.height>0) &&
                            document.documentElement.scrollWidth<=innerWidth && !overlap;
                        return {ok,overlap,wrapped:wrapped.map(e=>e.textContent),
                            height:Math.ceil(Math.max(...items.map(r=>r.bottom))),
                            title:Math.round(title.height)};
                    }""",font)
                    if not metrics["ok"] or (font<=20 and metrics['height']>h):
                        failures.append((kind,slug,font,metrics))
                    if font==27 and slug in ("index","m2","m3","s31"):
                        page.screenshot(path=proofs/f"{kind}-{slug}-large.png",full_page=True)
                heights[slug]=metrics["height"]
                page.screenshot(path=proofs/f"{kind}-{slug}.png",full_page=True)
            print(kind,"sections",heights,"available",h,flush=True)
            page.goto((OUT/'guide.html').as_uri())
            assert page.locator("section").count()==len(PAGES)+len(CHAPTERS)
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            for g,i in html_routes:
                for root,target in (("toc",f"m{g}"),(f"m{g}",f"s{i}"),(f"s{i}",f"m{g}"),(f"m{g}","toc")):
                    page.locator(f'#{root} a[href="#{target}"]').click()
                    assert page.url.endswith("#"+target)
        for width in (320,390,1120):
            page.set_viewport_size({"width":width,"height":844})
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth"),width
        browser.close()
        assert not failures,failures
print("Verified",len(CHAPTERS),"modules,",len(PAGES),"topics and renders, 2 orientations x 3 font sizes, cover and thumbnail")
print(hashlib.sha256(book.read_bytes()).hexdigest())
