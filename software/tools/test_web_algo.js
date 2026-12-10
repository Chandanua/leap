// Checks the web app (web/index.html) uses EXACTLY the same rules as the firmware.
//   g++ ... tools/test_score.cpp && ./test_score   (writes tools/cases.txt)
//   node tools/test_web_algo.js
const fs = require('fs'), path = require('path'), vm = require('vm');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'index.html'), 'utf8');
const algo = html.match(/<script id="algo">([\s\S]*?)<\/script>/)[1];
const ctx = {}; vm.createContext(ctx); vm.runInContext(algo + ';this.computeScore=computeScore;this.predictIn60=predictIn60;', ctx);
const file = process.argv[2] || path.join(__dirname, 'cases.txt');
const lines = fs.readFileSync(file, 'utf8').trim().split('\n');
let bad = 0;
for (const ln of lines) {
  const v = ln.split(' ').map(Number);
  const i = { dark: !!v[0], minuteOfDay: v[1], topOk: !!v[2], bottomOk: !!v[3], waterTop: v[4], waterBottom: v[6],
              cloudyDay: !!v[7], lowLevel: !!v[8], phFalling: !!v[9], faultAtNight: !!v[10] };
  const r = ctx.computeScore(i);
  const pr = ctx.predictIn60({ now: i, topIn60: v[11], botIn60: v[12], phIn60: v[13], phEvening: v[14] < 0 ? NaN : v[14] });
  if (r.score !== v[15] || r.reasons !== v[16] || pr.score !== v[17] || pr.reasons !== v[18]) { if (bad++ < 5) console.log('MISMATCH', ln, r, pr); }
}
console.log(`${lines.length} cases, ${bad} mismatches -> ${bad ? 'FAIL' : 'web app and firmware agree'}`);
process.exit(bad ? 1 : 0);
