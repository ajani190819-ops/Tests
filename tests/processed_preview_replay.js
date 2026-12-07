'use strict';
// Execute the scripts actually shipped in the single-file viewer. No browser,
// printer, plugin callbacks or owner file: this is synthetic/parser/UI evidence.
const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const path = require('node:path');
const root = path.resolve(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'tools/processed-gcode-preview.html'), 'utf8');
const script = id => {
  const found = html.match(new RegExp('<script id="' + id + '">([\\s\\S]*?)<\\/script>'));
  assert.ok(found, 'actual shipped script missing: ' + id);
  return found[1];
};
const context = vm.createContext({});
vm.runInContext(script('gcode-parser'), context);
const {parse, Parser, MAX_BYTES, MAX_SEGMENTS} = context.GcodePreview;
const json = value => JSON.parse(JSON.stringify(value));
const near = (a, b) => assert.ok(Math.abs(a - b) < 1e-7, a + ' != ' + b);
const prefix = 'G21\nG90\nM83\nG1 X0 Y0 Z0\n';
const mode = process.argv[2];
const cases = {
  linear() {
    let m = parse(prefix + 'G1 X10 Y2 Z0.2 E1\nG1 X12 E-1\nG1 X15\n');
    assert.deepEqual(json(m.segments), [[0,0,0,10,2,0.2,1,0],[10,2,0.2,12,2,0.2,0,0],[12,2,0.2,15,2,0.2,0,0]]);
    m = parse('G21\nG90\nG92 E0\nG1 X10 Y20 Z3\nG92 X0 Y0 Z0\nG1 X2 Y3 Z1 E1\nG91\nG1 X1 Z0.5 E1\n');
    assert.deepEqual(json(m.segments), [[10,20,3,12,23,4,1,0],[12,23,4,13,23,4.5,1,0]]);
    m = parse('G20\nG90\nM83\nG1 X0 Y0 Z0\nG1 X1 Y2 Z0.1 E0.01\n');
    near(m.segments[0][3], 25.4);near(m.segments[0][4], 50.8);near(m.segments[0][5], 2.54);
    m = parse('G21\nG90\nM82\nG1 X0 Y0 Z0\nG1 X1 E1\nG1 X2 E2\nG1 X3 E1.5\n');
    assert.deepEqual(json(m.segments.map(s => s[6])), [0,1,0]);assert.equal(m.unknownE, 1);
    // Relative deltas do not establish an unknown absolute extruder origin.
    m = parse(prefix + 'G1 X1 E1\nM82\nG1 X2 E5\nG1 X3 E6');
    assert.deepEqual(json(m.segments.map(s => s[6])), [1,0,1]);assert.equal(m.unknownE, 1);
    m = parse('G90\nG92 E7\nM83\nG1 X0 Y0 Z0\nG1 X1 E1\nM82\nG1 X2 E9');
    assert.deepEqual(json(m.segments.map(s => s[6])), [1,1]);assert.equal(m.unknownE, 0);
    m = parse(prefix + 'G1 X10 E1\nG28 X0\nG1 X50\nG1 X60 E1');
    assert.deepEqual(json(m.segments.map(s => [s[0],s[3]])), [[0,10],[50,60]]);
    assert.ok(m.unknownStarts >= 2);
    m = parse('\ufeff; comment\rG90\rM83\rG1X0Y0Z0\rG1X2.5Y-1E.3 (comment) ; trailing\r');
    assert.equal(m.segments[0][3], 2.5);assert.equal(m.segments[0][4], -1);
  },
  arcs() {
    const cw = parse(prefix + 'G2 X10 Y0 I5 J0 Z2 E1');
    const ccw = parse(prefix + 'G3 X10 Y0 I5 J0 E1');
    assert.equal(cw.arcCount, 1);assert.equal(cw.segments.length, 90);
    assert.ok(cw.segments.every(s => s[6] === 1));
    near(Math.max(...cw.segments.map(s => s[4])), 5);
    near(cw.segments[0][5], 2/90);near(cw.segments[44][5], 1);
    assert.ok(cw.segments.every((s,i) => !i || s[5] > cw.segments[i-1][5]));
    near(Math.min(...ccw.segments.map(s => s[4])), -5);
    assert.deepEqual(json(cw.segments.at(-1).slice(3,6)), [10,0,2]);
    for (const args of ['R5', 'I5 J0']) {
      const m = parse(prefix + 'G2 X10 Y0 ' + args + ' E1');
      near(Math.max(...m.segments.map(s => s[4])), 5);
    }
    const minor = parse(prefix + 'G2 X10 Y0 R10 E1');
    const major = parse(prefix + 'G2 X10 Y0 R-10 E1');
    assert.ok(major.segments.length > minor.segments.length * 3);
    const circle = parse(prefix + 'G3 X0 Y0 I5 J0 Z3 E1');
    assert.equal(circle.segments.length, 180);
    assert.deepEqual(json(circle.segments.at(-1).slice(3,6)), [0,0,3]);
    const absolute = parse(prefix + 'G90.1\nG2 X10 Y0 I5 J0 E1');
    assert.deepEqual(json(absolute.segments), json(parse(prefix + 'G2 X10 Y0 I5 J0 E1').segments));
    const offset = parse('G90\nM83\nG1 X10 Y10 Z0\nG92 X0 Y0\nG90.1\nG2 X10 Y0 I5 J0 E1');
    assert.deepEqual(json(offset.segments.at(-1).slice(3,6)), [20,10,0]);
  },
  reject() {
    const bad = ['G54','G18','G19','G29','G5 X1','M600','M200 D1.75','T1','G92','G92 F1',
      'G1 X1 X2','G1 XNaN','G1 XInfinity','G1 Q1','G1 X1000001','G1 X1e99999999',
      'G1 X1 G1 X2','M106 S1 G1 X2','M82 X1','T0 G1 X2','G90 X1','G21 X1','G4 X1',
      'G28 E1','G2 X1 Y0','G2 X1 R0.1','G2 X1 R2 I1','G2 X1 I1 J0 P2','G2 X1 I1 J0 K1',
      'G2 X2 I1 J0','G90.1\nG2 X10 I5','G1 X1 (bad','G1 X1 ((nested))',
      'N1 G1 X1*0','G1 X1*0','G1 X1\u0001'];
    for (const command of bad) assert.throws(() => parse(prefix + 'G1 X1 E1\n' + command), undefined, command);
    for (const raw of ['PK\x03\x04stuff','GCDEstuff','\0binary','\ufffdinvalid','; comments only\nM117 display']) {
      assert.throws(() => parse(raw));
    }
    assert.throws(() => parse('G92 X0\n' + prefix + 'G1 X1 E1'), /origin is unknown/);
    assert.throws(() => parse('G2 X1 Y1 I1 J1 E1'), /origin is unknown/);
  },
  layers() {
    const m = parse(prefix + 'G1 X1 E1\n;LAYER_CHANGE\n; layer_num = 1\nG1 X2 Z0.2 E1\n;LAYER_CHANGE\n; layer_num = 2\nG1 X3 Z0.25 E1\nG1 X4 Z0.3 E1\n');
    assert.equal(m.marked, true);assert.equal(m.prelude, true);assert.equal(m.layers, 3);
    assert.deepEqual(json(m.segments.map(s => s[7])), [0,1,2,2]);
    const first = parse(';LAYER:0\n' + prefix + 'G1 X1 E1\n;LAYER:1\nG1 X2 E1');
    assert.equal(first.layers, 2);assert.equal(first.prelude, false);
    const unlabelled = parse(prefix + 'G1 X1 Z0.1 E1\nG1 X2 Z0.2 E1\nG1 X3 Z0.3 E1');
    assert.equal(unlabelled.marked, false);assert.equal(unlabelled.layers, 1);
    assert.equal(parse('; wave-overhangs v1\n; unlayered-infill v2\n; wave-overhangsX\n' + prefix + 'G1 X1 E1').markers, 2);
  },
  bounds() {
    assert.throws(() => parse(' '.repeat(MAX_BYTES + 1)), /oversized/);
    assert.throws(() => parse('\n'.repeat(500001)), /Line limit/);
    assert.throws(() => parse(';'.repeat(65537)), /line-length/);
    assert.throws(() => parse(prefix + 'G2 X2000 I1000 J0 E1'), /sampling limit/);
    assert.throws(() => parse(prefix + 'G20\nG1 X999999'), /Coordinate limit/);
    const p = new Parser();p.feed('G90');p.feed('M83');p.feed('G1 X0 Y0 Z0');p.feed('G91');
    for (let i=0;i<MAX_SEGMENTS;i++) p.feed('G1 X1 E0.1');
    assert.throws(() => p.feed('G1 X1 E0.1'), /Segment limit/);
  },
  fixtures() {
    for (const [name, expected] of [['test-prints/t2-curved-perimeters/clean.gcode',7253],['test-prints/t3-multi-overhang/t3_20m37s.gcode',51046],['tests/fixtures/Cube^2_3m53s.gcode',2758]]) {
      const file = path.join(root, name), before = fs.readFileSync(file), stat = fs.statSync(file);
      const m = parse(before.toString('utf8'));
      assert.equal(m.segments.length, expected);assert.ok(m.marked);
      if (name.startsWith('test-prints/')) {
        assert.ok(m.markers > 0);
        assert.ok(m.segments.some(s => s[6] && Math.abs(s[2]-s[5]) > 0.00001));
      }
      assert.equal(crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex'), crypto.createHash('sha256').update(before).digest('hex'));
      assert.equal(fs.statSync(file).mtimeMs, stat.mtimeMs);
    }
  },
  async ui() {
    class Element {
      constructor() {this.listeners={};this.value='0';this.checked=false;this.textContent='';this.disabled=false;this.clientWidth=900;this.clientHeight=550;this.files=[];}
      addEventListener(name, callback) {this.listeners[name]=callback;}
      set innerHTML(_) {throw new Error('File data must never become HTML');}
      setPointerCapture() {}
      async emit(name, event={}) {if(this.listeners[name])await this.listeners[name].call(this,event);}
    }
    const elements = Object.fromEntries([...html.matchAll(/\bid="([^"]+)"/g)].map(m => [m[1],new Element()]));
    elements.view.value='iso';
    let moves=[], frames=[];
    const drawing={clearRect(){moves=[];},beginPath(){},stroke(){},fillText(){},moveTo(x,y){moves.push([x,y]);},lineTo(x,y){moves.push([x,y]);}};
    elements.plot.getContext=()=>drawing;
    const sandbox={TextDecoder,Promise,setTimeout,requestAnimationFrame:callback=>frames.push(callback),window:{devicePixelRatio:1.25,addEventListener(){}},document:{getElementById:id=>elements[id]}};
    const ui=vm.createContext(sandbox);
    vm.runInContext(script('gcode-parser')+'\n'+script('gcode-ui'),ui);
    const flush=()=>{const current=frames;frames=[];current.forEach(f=>f());};flush();
    const file=(name,text)=>({name,size:Buffer.byteLength(text),async arrayBuffer(){return new TextEncoder().encode(text).buffer;}});
    const choose=async f=>{elements.file.files=[f];await elements.file.emit('change');flush();};
    const good=';LAYER_CHANGE\n'+prefix+'G1 X10 Z0.2 E1\nG1 Y5\n;LAYER_CHANGE\nG1 X5 Z0.4 E1\n';
    await choose(file('<img src=x onerror=alert(1)>.gcode',good));
    assert.ok(elements.status.textContent.startsWith('<img'));assert.ok(!elements.status.className);assert.ok(!elements.layer.disabled);assert.equal(elements.layer.max,'1');assert.ok(moves.length>0);
    const iso=JSON.stringify(moves);elements.view.value='top';await elements.view.emit('change');flush();assert.notEqual(JSON.stringify(moves),iso);
    elements.single.checked=true;elements.layer.value='0';await elements.layer.emit('input');flush();assert.equal(moves.length,2);
    elements.travel.checked=true;await elements.travel.emit('input');flush();assert.equal(moves.length,4);
    await elements.fit.emit('click');flush();assert.equal(elements.view.value,'iso');
    await elements.plot.emit('pointerdown',{button:0,clientX:1,clientY:2,pointerId:3});
    await elements.plot.emit('pointercancel');const cancelled=JSON.stringify(moves);
    await elements.plot.emit('pointermove',{clientX:100,clientY:120});flush();assert.equal(JSON.stringify(moves),cancelled);
    await choose(file('unsupported.gcode',good+'G54\n'));assert.equal(elements.status.className,'error');assert.equal(moves.length,0);assert.equal(elements.layerLabel.textContent,'No preview');
    let read=0;await choose({name:'large.gcode',size:MAX_BYTES+1,arrayBuffer(){read++;throw Error('must not read');}});assert.equal(read,0);assert.equal(elements.status.className,'error');
    await choose({name:'bad.gcode',size:1,async arrayBuffer(){return Uint8Array.of(255).buffer;}});assert.equal(elements.status.className,'error');
    let resolve;const pending={name:'stale.gcode',size:good.length,arrayBuffer(){return new Promise(done=>{resolve=done;});}};
    elements.file.files=[pending];const loading=elements.file.emit('change');
    await choose(file('new.gcode',good));resolve(new TextEncoder().encode(good).buffer);await loading;flush();assert.ok(elements.status.textContent.startsWith('new.gcode'));
    await elements.clear.emit('click');flush();assert.equal(moves.length,0);assert.equal(elements.file.value,'');assert.ok(elements.layer.disabled);assert.equal(elements.details.textContent,'');
    assert.match(html,/connect-src 'none'/);assert.doesNotMatch(script('gcode-ui'),/fetch\(|XMLHttpRequest|WebSocket|localStorage|indexedDB|innerHTML/);
  },
};
(async () => {assert.ok(Object.hasOwn(cases,mode),'unknown replay');await cases[mode]();console.log('Processed G-code '+mode+' passed');})().catch(error=>{console.error(error);process.exitCode=1;});
