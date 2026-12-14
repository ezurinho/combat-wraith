#include "replay_css.hpp"

#include <sstream>

namespace app {

// The replay stylesheet: one flat warm palette, no gradient and no shadow.
std::string replayCss()
{
    std::ostringstream css;
    css << "body{margin:0;background:#0d1115;color:#f2f0e9;font:14px/1.45 system-ui,sans-serif}";
    css << "main{max-width:980px;margin:0 auto;padding:20px}";
    css << "header{display:flex;justify-content:space-between;align-items:flex-start;gap:16px;margin-bottom:14px}";
    css << "h1{font-size:24px;line-height:1.15;margin:0 0 5px}p{margin:0 0 14px;color:#a6a39b}";
    css << ".byline{color:#f2f0e9;border:1px solid #3a434e;padding:4px 8px;font-size:12px;white-space:nowrap}";
    css << ".facts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:1px;background:#2b323a;border:1px solid #2b323a;margin:0 0 12px}";
    css << ".facts div{background:#161b20;padding:8px}.facts span{display:block;color:#a6a39b;font-size:11px;text-transform:uppercase;letter-spacing:.06em}.facts b{display:block;margin-top:3px;font-size:15px;font-weight:600}";
    css << "canvas{display:block;width:100%;height:auto;background:#161b20;border:1px solid #2b323a}";
    css << "canvas:focus-visible{outline:2px solid #f2f0e9;outline-offset:2px}";
    css << "div.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:12px}";
    css << "button,select{background:#1d232a;color:#f2f0e9;border:1px solid #3a434e;padding:7px 11px;min-height:34px;font:inherit;cursor:pointer}";
    css << "button:hover,select:hover{background:#222b35}button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:2px solid #f2f0e9;outline-offset:2px}";
    css << "button[aria-pressed=true]{border-color:#79a7ff}";
    css << "input[type=range]{flex:1 1 160px;min-width:100px;min-height:34px;accent-color:#79a7ff}";
    css << "#frame,#clock,#cells-count{white-space:nowrap;font-variant-numeric:tabular-nums}";
    css << "#cells-count{color:#a6a39b;font-size:12px}";
    css << ".shortcuts{color:#a6a39b;font-size:12px;margin:4px 0 0}";
    css << "div.marks{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}";
    css << "button.mark{padding:3px 7px;font-size:12px;color:#a6a39b;min-height:28px}";
    css << "div.timeline{position:relative;height:26px;margin-top:10px;border:1px solid #2b323a;background:#161b20}";
    css << "div.timeline button{position:absolute;top:2px;width:12px;height:22px;padding:0;border:1px solid #0d1115;transform:translateX(-50%)}";
    css << "div.timeline button.hit{background:#d8b25e}";
    css << "div.timeline button.down,div.timeline button.wipe{background:#e06c75}";
    css << "div.legend{display:flex;gap:14px;align-items:center;margin-top:6px;font-size:12px;color:#a6a39b}";
    css << "div.legend i{display:inline-block;width:9px;height:9px;margin-right:4px;vertical-align:-1px}";
    css << "div.legend i.hit{background:#d8b25e}div.legend i.down{background:#e06c75}";
    css << "div.dps{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}";
    css << "div.dps-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}";
    css << "div.dps-head b{color:#d8b25e;font-weight:600}";
    css << "div.dps-bars{display:flex;align-items:flex-end;gap:1px;height:48px}";
    css << "div.dps-bars i{flex:1 1 0;min-width:2px;min-height:1px;background:#d8b25e}";
    css << "div.health{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}";
    css << "div.health-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}";
    css << "div.health-head b{color:#f2f0e9;font-weight:600}";
    css << "div.first-down{display:flex;justify-content:space-between;gap:8px;margin-top:8px;border:1px solid #2b323a;background:#161b20;padding:8px;color:#a6a39b;font-size:12px}";
    css << "div.first-down b{color:#f2f0e9;font-weight:600}";
    css << "div.health svg{display:block;width:100%;height:96px;background:#161b20}";
    css << "div.health svg .grid{stroke:#2b323a;stroke-width:1}";
    css << "div.health svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}";
    css << "div.health svg polyline.blue{stroke:#79a7ff}";
    css << "div.health svg polyline.red{stroke:#e06c75}";
    css << "div.health svg line.down{stroke:#e06c75;stroke-width:1;stroke-dasharray:3 3;opacity:.65}";
    css << "p.health-empty{margin:0;color:#a6a39b;font-size:12px}";
    css << "p.alive-note{margin:6px 0 0;color:#a6a39b;font-size:12px}";
    css << "div.share{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}";
    css << "div.share-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}";
    css << "div.share-head b{color:#f2f0e9;font-weight:600}";
    css << "div.share-row{display:grid;grid-template-columns:46px minmax(80px,1fr) 118px;gap:8px;align-items:center;margin-top:6px;font-size:12px}";
    css << "div.share-track{height:10px;background:#1d232a}";
    css << "div.share-track i{display:block;height:10px;background:#79a7ff}";
    css << "div.share-row.red i{background:#e06c75}";
    css << "div.share-row b{text-align:right;font-weight:400;color:#f2f0e9}";
    css << "p.share-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}";
    css << "div.trade{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}";
    css << "div.trade-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}";
    css << "div.trade-head b{color:#f2f0e9;font-weight:400}";
    css << "div.trade-head .dealt-key{color:#77c7a8}div.trade-head .taken-key{color:#d8b25e}";
    css << "div.trade-row{display:grid;grid-template-columns:46px minmax(120px,1fr) 190px;gap:8px;align-items:center;margin-top:6px;font-size:12px}";
    css << "div.trade-meters{display:grid;gap:3px}";
    css << "div.trade-track{height:7px;background:#1d232a}";
    css << "div.trade-track i{display:block;height:7px}";
    css << "div.trade-track i.dealt{background:#77c7a8}";
    css << "div.trade-track i.taken{background:#d8b25e}";
    css << "div.trade-row b{text-align:right;font-weight:400;color:#f2f0e9}";
    css << "p.trade-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}";
    css << "div.spread{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}";
    css << "div.spread-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}";
    css << "div.spread-head b{color:#f2f0e9;font-weight:400}";
    css << "div.spread svg{display:block;width:100%;height:86px;background:#161b20}";
    css << "div.spread svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}";
    css << "div.spread svg polyline.blue{stroke:#79a7ff}div.spread svg polyline.red{stroke:#e06c75}";
    css << "div.spread svg polyline.lead{stroke:#f2f0e9}div.spread svg line.zero{stroke:#3f4853;stroke-width:1;stroke-dasharray:4 4}";
    css << "p.spread-note,p.spread-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}";
    css << "div.doctor-bar{margin:8px 0 12px}div.doctor-bar button{border-color:#79a7ff;color:#f2f0e9}";
    css << "section.doctor{border:1px solid #3a434e;background:#161b20;padding:10px;margin:0 0 12px}";
    css << "section.doctor h2{font-size:15px;margin:0 0 8px}section.doctor[hidden]{display:none}";
    css << "div.doctor-row{display:flex;justify-content:space-between;gap:12px;border-top:1px solid #2b323a;padding:5px 0;font-size:12px;color:#a6a39b}";
    css << "div.doctor-row b{color:#f2f0e9;font-weight:400;text-align:right}";
    css << "p.doctor-cause{margin:8px 0;color:#d8b25e;font-size:12px}";
    css << "details.data-table{margin-top:8px;border-top:1px solid #2b323a;padding-top:7px;color:#a6a39b;font-size:12px}";
    css << "details.data-table summary{cursor:pointer;color:#f2f0e9;min-height:32px}";
    css << "details.data-table table{width:100%;border-collapse:collapse;margin-top:6px;font-variant-numeric:tabular-nums}";
    css << "details.data-table caption{text-align:left;color:#a6a39b;padding:4px 0}";
    css << "details.data-table th,details.data-table td{text-align:right;border-top:1px solid #2b323a;padding:4px 6px}details.data-table th:first-child,details.data-table td:first-child{text-align:left}";
    css << "@media(max-width:520px){header{display:block}.byline{display:inline-block;margin-top:2px}.facts{grid-template-columns:repeat(2,minmax(0,1fr))}div.trade-head{display:block}div.trade-head b{display:block;margin-top:4px}div.trade-row{grid-template-columns:40px minmax(90px,1fr)}div.trade-row b{grid-column:2;text-align:left}div.doctor-row{display:block}div.doctor-row b{display:block;text-align:left;margin-top:2px}}";
    css << "footer{margin-top:16px;color:#8b99ae;font-size:12px}";
    css << "</style><style>";
    css << ":root{--bg:#0d1115;--panel:#161b20;--line:#2b323a;--line2:#3a434e;--text:#f2f0e9;--muted:#a6a39b;--blue:#79a7ff;--red:#e06c75;--amber:#d8b25e;--green:#77c7a8;--radius:6px}";
    css << "html{background:var(--bg)}body{font:16px/1.6 ui-sans-serif,system-ui,-apple-system,'Segoe UI',sans-serif;background:var(--bg);color:var(--text);border-top:3px solid var(--amber);-webkit-font-smoothing:antialiased;text-rendering:optimizeLegibility}";
    css << "main{max-width:1040px;padding:30px 22px 44px}header{align-items:flex-end;border-bottom:1px solid var(--line);padding-bottom:16px;margin-bottom:18px}h1{font-size:30px;line-height:1.1;letter-spacing:-.03em;margin:0 0 6px;font-weight:700}header p{font-size:14px;margin:0;color:var(--muted)}";
    css << ".kicker{display:block;color:var(--amber);font-size:11px;font-weight:600;letter-spacing:.12em;text-transform:uppercase;margin-bottom:7px}.byline{border:1px solid var(--line2);background:transparent;border-radius:999px;padding:5px 10px;font-size:11px;letter-spacing:.04em;text-transform:uppercase}";
    css << ".facts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:0;border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;background:var(--panel)}.facts div{padding:12px 14px;border-left:1px solid var(--line);background:transparent}.facts div:first-child{border-left:0}.facts span{font-size:11px;letter-spacing:.1em;color:var(--muted)}.facts b{font-size:18px;font-weight:650;margin-top:2px;letter-spacing:-.01em;font-variant-numeric:tabular-nums}";
    css << ".section-title{display:flex;align-items:center;gap:8px;margin:30px 0 10px;font-size:12px;line-height:1;letter-spacing:.12em;text-transform:uppercase;color:var(--muted);font-weight:600}.section-title span{color:var(--amber);font-variant-numeric:tabular-nums}";
    css << ".notice{border:1px solid var(--line);border-left:3px solid var(--amber);background:var(--panel);padding:10px 12px;margin:12px 0;border-radius:0 var(--radius) var(--radius) 0;color:var(--muted);font-size:13px}.notice b{color:var(--text)}";
    css << ".control{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.control-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.control-head b{font-size:12px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:500}.control-strip{display:flex;gap:1px;height:20px;margin-top:8px;padding:2px;background:var(--bg);border:1px solid var(--line)}.control-strip i{display:block;flex:1 1 0;min-width:2px;height:100%}.control-strip i.blue{background:var(--blue)}.control-strip i.red{background:var(--red)}.control-strip i.even{background:#3f4853}.control-legend{display:flex;gap:12px;margin-top:7px;font-size:11px;color:var(--muted)}.control-legend i{display:inline-block;width:8px;height:8px;margin-right:4px}.control-legend i.blue{background:var(--blue)}.control-legend i.red{background:var(--red)}.control-legend i.even{background:#3f4853}.control-note{margin:8px 0 0;color:var(--muted);font-size:12px}";
    css << ".dps,.health,.spread,.share,.trade,.first-down{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}";
    css << ".swing{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.swing-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.swing-head b{font-size:19px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:650;font-variant-numeric:tabular-nums}.swing-note{margin:7px 0 0;color:var(--muted);font-size:13px}#swing-jump{margin-top:9px}";
    css << ".dps-head,.health-head,.spread-head,.share-head,.trade-head{font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted);margin-bottom:8px}.dps-head b,.health-head b,.spread-head b,.share-head b,.trade-head b{font-size:12px;letter-spacing:0;text-transform:none;font-weight:500}";
    css << "button,select{background:#1d232a;color:var(--text);border:1px solid var(--line2);border-radius:4px;padding:8px 13px;min-height:40px;font:inherit;font-weight:500;cursor:pointer}button:hover,select:hover{background:#222b35}button[aria-pressed=true]{border-color:var(--blue);background:#1c2732}input[type=range]{accent-color:var(--blue)}button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:2px solid var(--text);outline-offset:2px}";
    css << ".doctor-bar button{border-color:var(--blue)}section.doctor{border:1px solid var(--line2);border-radius:var(--radius);background:var(--panel);padding:12px;margin:0 0 12px}section.doctor[aria-busy=true]{border-color:var(--blue)}section.doctor h2{font-size:15px;margin:0 0 8px}.doctor-actions{display:flex;gap:8px;margin-top:10px}div.doctor-row{font-size:12px;padding:6px 0}div.doctor-row b{font-weight:500}";
    css << "details.data-table table{font-size:12px}details.data-table summary{min-height:36px}footer{font-size:11px;letter-spacing:.02em}";
    css << "@media(max-width:640px){main{padding:20px 16px 32px}h1{font-size:27px}.facts{grid-template-columns:repeat(2,minmax(0,1fr))}.facts div:nth-child(3){border-left:0;border-top:1px solid var(--line)}.facts div:nth-child(4){border-top:1px solid var(--line)}div.trade-head{display:block}div.trade-head b{display:block;margin-top:4px}div.trade-row{grid-template-columns:40px minmax(90px,1fr)}div.trade-row b{grid-column:2;text-align:left}div.doctor-row{display:block}div.doctor-row b{display:block;text-align:left;margin-top:2px}}";
    css << "@media(max-width:400px){main{padding:14px 12px 28px}header{display:block}h1{font-size:24px}.swing-head{display:block}.leadtime-head{display:block}.swing-head b{display:block;margin-top:4px}.leadtime-head b{display:block;margin-top:4px}#swing-jump{width:100%}.byline{display:inline-block;margin-top:8px}.facts b{font-size:14px}.section-title{margin:18px 0 6px}.control-head{display:block}.control-head b{display:block;margin-top:3px}.share-row{grid-template-columns:38px minmax(64px,1fr) 92px;gap:6px}.bar{gap:6px}button{padding:7px 10px}.doctor-actions{flex-wrap:wrap}}";
    css << ".leadtime{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.leadtime-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.leadtime-head b{font-size:19px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:650;font-variant-numeric:tabular-nums}.leadtime-bar{display:flex;height:8px;margin-top:9px;background:#1d232a;overflow:hidden}.leadtime-bar span{display:block;height:100%}.leadtime-bar .lt-blue{background:var(--blue)}.leadtime-bar .lt-red{background:var(--red)}.leadtime-bar .lt-even{background:#3f4853}.leadtime-note{margin:7px 0 0;color:var(--muted);font-size:13px}";
    css << "[hidden]{display:none!important}";
    return css.str();
}

} // namespace app
