const fs = require('node:fs');
const path = require('node:path');
const validator = require('./.validator/package');

const filename = path.resolve(process.argv[2]);
const resourceRoot = process.argv[4] ? path.resolve(process.argv[4]) : path.dirname(filename);
validator.validateBytes(new Uint8Array(fs.readFileSync(filename)), {
  uri: path.basename(filename), maxIssues: 0,
  externalResourceFunction: async uri => new Uint8Array(
    await fs.promises.readFile(path.resolve(resourceRoot, decodeURIComponent(uri))))
}).then(report => {
  const reportPath = process.argv[3];
  if (reportPath) fs.writeFileSync(reportPath, JSON.stringify(report, null, 2));
  console.log(JSON.stringify({ ...report.issues, messages: report.issues.messages.sort((a, b) => a.severity - b.severity).slice(0, 12) }, null, 2));
  process.exitCode = report.issues.numErrors ? 1 : 0;
}).catch(error => { console.error(error); process.exitCode = 1; });
