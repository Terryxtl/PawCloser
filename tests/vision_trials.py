"""Offline checks for the viewer's actual trial script. Requires Node.js."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
viewer = root / "tools/vision_debug.py"
compile(viewer.read_text(encoding="utf8"), str(viewer), "exec")
html = (root / "tools/vision_debug.html").read_text(encoding="utf8")
script = html.split("<script>")[1].split("</script>")[0]
node = sys.argv[1] if len(sys.argv) > 1 else "node"
subprocess.run([node, "--check"], input=script.encode(), check=True)
setup = """
const assert=require('node:assert/strict');
const controls={};
const $=id=>controls[id]??={selectedOptions:[{text:'test'}],add(){}};
const Option=class {};
const setInterval=()=>{};
"""
checks = """
let sequence=0;
function frame(action=0,accepted=false,pair=true,source='replay'){
 const d={ms:sequence*200,sequence:sequence++,points:[],backend:'mock',pair,source,action,accepted};
 observe(d);last={d};showTrials();
}
function run(kind,id){
 assert.equal($(kind).disabled,false);
 $(kind).onclick();
 frame();
 for(let i=1;i<=20;i++)frame(i===1||i===2&&id===2?id:0,i===1);
 assert.equal(trial,null);
}
frame();
assert.equal(names.length,13);
for(let id=1;id<=12;id++){
 $('target').value=id;showTrials();
 run('manual',id);
 run('manual',id===1?2:1);
 $('manual').onclick();finishTrial('手动停止');
 assert.equal(session.aborted[id],1);
 assert.deepEqual(session.manual[id],[{calls:1,accepted:1},{calls:0,accepted:0}]);
}
assert.equal(session.left.length,0);
for(let i=0;i<20;i++)run('left',1);
assert.equal($('left').disabled,true);
$('negative').onclick();frame();frame(1);frame(6,true);frame(1,true);
for(let i=3;i<9000;i++)frame();
assert.equal(session.negative.status,'完整');
assert.equal(session.negative.calls,2);
assert.equal(session.negative.accepted,1);
assert.match($('summary').textContent,/回放/);
assert.doesNotMatch($('summary').textContent,/达标/);
last=null;frame(0,false,false,'live');
$('target').value=11;showTrials();assert.equal($('manual').disabled,true);
$('target').value=3;showTrials();$('manual').onclick();sequence++;frame(0,false,false,'live');
assert.equal(session.aborted[3],1);
assert.equal(session.manual[3].length,0);
// Three models on the same frames. Only Full answers the trial.
last=null;sequence=0;
function shared(action,x=0){
 const points=Array.from({length:63},(_,i)=>i%3?.5:.5+x);
 const m=(model,action)=>({model,action,accepted:!!action,points,width:.1,inference:model==='full'?9:6});
 const models=[m('pet',0),m('lite',0),m('full',action)];
 const d={...models[0],points:[],ms:sequence*200,sequence:sequence++,backend:'mock',pair:false,source:'live',models};
 compare(d);observe(d);last={d};showTrials();showVersus();
}
shared(0);
$('target').value=7;showTrials();$('manual').onclick();
for(let i=0;i<=20;i++)shared(i===3?7:0,i%2?.01:0);
assert.deepEqual(session.manual[7],[{calls:0,accepted:0,models:{pet:false,lite:false,full:true}}]);
assert.match($('summary').textContent,/桌宠 0.1 · Lite 0.1 · Full 1.1/);
assert.equal(versus.rows.get('full').counts[7],1);
assert.ok(Math.abs(middle(versus.rows.get('full').shake)-.2)<1e-6);
assert.match($('versusRows').innerHTML,/Full.*9.0 ms.*100.0%.*捏合 1/);
"""
logic = script[script.index("const names="):script.index("function draw()")]
subprocess.run([node], input=(setup + logic + checks).encode(), check=True)
