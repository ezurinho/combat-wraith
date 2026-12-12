#include "replay.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace app {

namespace {

std::string escapeHtml(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string escapeScript(std::string text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '<' && i + 1 < text.size() && text[i + 1] == '/') {
            out += "<\\/";
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

} // namespace

std::string replayHtml(const nlohmann::json& trace)
{
    nlohmann::json frames = nlohmann::json::array();
    if (trace.contains("frames") && trace["frames"].is_array()) {
        for (const auto& f : trace["frames"]) {
            if (!f.is_object()) continue;
            nlohmann::json row;
            row["t"] = f.value("t", 0.0);
            row["players"] = nlohmann::json::array();
            if (f.contains("players") && f["players"].is_array()) {
                for (const auto& p : f["players"]) {
                    if (!p.is_object()) continue;
                    const nlohmann::json* pos = nullptr;
                    if (p.contains("head") && p["head"].is_array() && p["head"].size() == 3) pos = &p["head"];
                    else if (p.contains("body") && p["body"].is_array() && p["body"].size() == 3) pos = &p["body"];
                    if (!pos) continue;
                    row["players"].push_back({
                        { "x", (*pos)[0] }, { "z", (*pos)[2] },
                        { "team", p.value("team", 0) },
                        { "hp", p.value("health", -1.0) }
                    });
                }
            }
            frames.push_back(std::move(row));
        }
    }

    const std::string data = escapeScript(frames.dump());
    const size_t count = frames.size();
    const std::string captured = escapeHtml(trace.value("captured", std::string("unknown")));
    std::ostringstream html;
    html << "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
         << "<title>Combat Wraith fight replay</title><style>"
         << "body{margin:0;background:#10151d;color:#e6ecf8;font:14px system-ui,sans-serif}"
         << "main{max-width:960px;margin:0 auto;padding:20px}"
         << "h1{font-size:20px;margin:0 0 4px}p{margin:0 0 14px;color:#9aa7bc}"
         << "canvas{display:block;width:100%;height:auto;background:#151c27;border:1px solid #2a3546}"
         << "div.bar{display:flex;gap:10px;align-items:center;margin-top:12px}"
         << "button,select{background:#1d2735;color:#e6ecf8;border:1px solid #35445a;padding:6px 10px;font:inherit}"
         << "input[type=range]{flex:1;accent-color:#7d9cff}"
         << "div.marks{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}"
         << "button.mark{padding:3px 7px;font-size:12px;color:#9aa7bc}"
         << "footer{margin-top:16px;color:#7f8ca1;font-size:12px}"
         << "</style></head><body><main>"
         << "<h1>Combat Wraith fight replay</h1>"
         << "<p data-replay=\"" << count << "\">" << count << " frames from a real trace, captured "
         << captured << ".</p>"
         << "<canvas id=\"stage\" width=\"920\" height=\"560\"></canvas>"
         << "<div class=\"bar\"><button id=\"play\">Play</button>"
         << "<button id=\"prev\" title=\"Go back one frame\">Prev</button>"
         << "<button id=\"next\" title=\"Go forward one frame\">Next</button>"
         << "<input id=\"scrub\" type=\"range\" min=\"0\" max=\"" << (count ? count - 1 : 0) << "\" value=\"0\">"
         << "<span id=\"frame\">Frame 0 / " << count << "</span>"
         << "<span id=\"clock\">0.0 s</span></div>"
         << "<div class=\"marks\" id=\"marks\" aria-label=\"Time marks\"></div>"
         << "<footer>Positions are the recorded head or body points. Team 0 is blue, team 1 is red. Health bars show the recorded value. made by ezur</footer>"
         << "<script>const frames=" << data << ";"
         << "const c=document.getElementById('stage'),g=c.getContext('2d');"
         << "const play=document.getElementById('play'),prev=document.getElementById('prev'),next=document.getElementById('next'),scrub=document.getElementById('scrub'),clock=document.getElementById('clock'),frame=document.getElementById('frame');"
         << "let i=0,playing=false,last=0;"
         << "function bounds(){let x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;for(const f of frames)for(const p of f.players){x0=Math.min(x0,p.x);x1=Math.max(x1,p.x);z0=Math.min(z0,p.z);z1=Math.max(z1,p.z);}if(x0>x1)return{x0:-10,x1:10,z0:-10,z1:10};const pad=4;return{x0:x0-pad,x1:x1+pad,z0:z0-pad,z1:z1+pad};}"
         << "const B=bounds();"
         << "function draw(){g.fillStyle='#151c27';g.fillRect(0,0,c.width,c.height);const f=frames[i]||{t:0,players:[]};g.strokeStyle='#2a3546';g.lineWidth=1;for(let n=1;n<8;n++){const x=n*c.width/8,y=n*c.height/8;g.beginPath();g.moveTo(x,0);g.lineTo(x,c.height);g.moveTo(0,y);g.lineTo(c.width,y);g.stroke();}const sx=c.width/(B.x1-B.x0),sz=c.height/(B.z1-B.z0);for(const p of f.players){const x=(p.x-B.x0)*sx,z=(p.z-B.z0)*sz;g.fillStyle=p.team===1?'#e46a6a':p.team===0?'#7d9cff':'#8fd694';g.beginPath();g.arc(x,z,6,0,Math.PI*2);g.fill();if(p.hp>=0){g.fillStyle='#e6ecf8';g.fillRect(x-8,z-14,16,3);g.fillStyle='#8fd694';g.fillRect(x-8,z-14,16*Math.max(0,Math.min(1,p.hp)),3);}}clock.textContent=f.t.toFixed(1)+' s';frame.textContent='Frame '+(frames.length?i+1:0)+' / '+frames.length;scrub.value=i;}"
         << "function tick(now){if(playing&&frames.length){if(now-last>80){i=(i+1)%frames.length;last=now;}requestAnimationFrame(tick);}draw();}"
         << "function stopAt(at){playing=false;play.textContent='Play';i=Math.max(0,Math.min(frames.length-1,at));draw();}"
         << "play.onclick=()=>{playing=!playing;play.textContent=playing?'Pause':'Play';if(playing){last=performance.now();requestAnimationFrame(tick);}};"
         << "prev.onclick=()=>stopAt(i-1);next.onclick=()=>stopAt(i+1);"
         << "scrub.oninput=()=>{playing=false;play.textContent='Play';i=+scrub.value;draw();};"
         << "const marks=document.getElementById('marks');for(let n=0;n<frames.length;n++){if(frames.length>12&&n%Math.ceil(frames.length/12)!==0)continue;const m=document.createElement('button');m.type='button';m.className='mark';m.dataset.frame=n;m.textContent=frames[n].t.toFixed(1)+' s';m.onclick=()=>stopAt(n);marks.appendChild(m);}draw();"
         << "</script></main></body></html>\n";
    return html.str();
}

bool writeReplay(const std::string& tracePath, const std::string& outPath)
{
    std::ifstream in(tracePath);
    if (!in) {
        std::printf("[replay] cannot read %s\n", tracePath.c_str());
        return false;
    }
    nlohmann::json trace;
    try {
        in >> trace;
    } catch (const std::exception& exc) {
        std::printf("[replay] %s is not valid JSON: %s\n", tracePath.c_str(), exc.what());
        return false;
    }
    const std::string html = replayHtml(trace);
    std::ofstream out(outPath, std::ios::binary);
    if (!out) {
        std::printf("[replay] cannot write %s\n", outPath.c_str());
        return false;
    }
    out << html;
    if (!out.good()) {
        std::printf("[replay] write failed: %s\n", outPath.c_str());
        return false;
    }
    std::printf("[replay] wrote %s\n", outPath.c_str());
    return true;
}

} // namespace app
