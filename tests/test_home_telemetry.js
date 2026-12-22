// Exercise the actual home renderers without a browser, hardware or network.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const html = fs.readFileSync(require.resolve('../dashboard_source.html'), 'utf8');
const elements = new Map();
function $(id) {
  if (!elements.has(id)) elements.set(id, {
    dataset: {}, style: {setProperty(k,v) { this[k]=v; }}, classList: {toggle(){}}
  });
  return elements.get(id);
}
const ctx = { $, document: {getElementById:$}, window:{}, carSel:{model:'Y'},
  nagCfg:{}, renderApPresentation:()=>({}), renderR79Summary(){}, renderHomeBlinkerState(){} };
vm.runInNewContext(html.slice(html.indexOf('function renderHomeFast(s)'),html.indexOf('function renderHomeSlow(s)')),ctx);
vm.runInNewContext(html.slice(html.indexOf('window.renderHomeBodyTpms=function'),html.indexOf('function syncCarCfgUI()')),ctx);
const battery = {socValid:true,socTenths:685,rangeValid:true,rangeKm:300};
ctx.renderHomeFast({battery});
assert.equal($('topBatPct').textContent,'68%');
assert.equal($('topBatRange').textContent,'300 km');
ctx.renderHomeFast({battery:{...battery,socValid:false}});
assert.equal($('topBatPct').textContent,'—');
assert.equal($('batPctVal').textContent,'—');
assert.equal($('batRing').style['--pct'],'0');
assert.equal($('topBatRange').textContent,'300 km');
assert.match($('batFullRange').innerHTML,/^—/);
ctx.renderHomeFast({battery:{...battery,rangeValid:false}});
assert.equal($('batPctVal').textContent,'68');
assert.equal($('topBatRange').textContent,'—');
assert.match($('batRange').innerHTML,/^—/);
const body = {valid102:true,valid103:true,valid2E1:true,valid25D:true,allClosed:true};
const summary = b => { ctx.window.renderHomeBodyTpms({body:b}); return $('cmClosureSummary').textContent; };
assert.equal(summary(body),'全车门盖已关闭');
assert.equal(summary({valid102:true}),'等待车身报文');
assert.equal(summary({...body,allClosed:false}),'等待车身报文');
assert.match(summary({valid102:true,fl:true}),/主驾/);
assert.equal(summary({}),'等待车身报文');
