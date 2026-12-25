const fs = require('fs');
const path = require('path');
const {execSync} = require('child_process');

const rootDir = path.join(__dirname, '..');
const buildDir = path.join(rootDir, 'build');

// Copy the demo files.
fs.cpSync(path.join(__dirname, 'data'), path.join(buildDir, 'data'), {recursive: true});
fs.copyFileSync(path.join(__dirname, 'style.css'), path.join(buildDir, 'style.css'));

// Point the bundle to the built processor.
const bundlePath = path.join(buildDir, 'bundle.js');
const bundle = fs.readFileSync(bundlePath, 'utf8');
if (!bundle.includes('../src/processor.js')) {
  throw new Error('failed to find the processor path in bundle.js');
}
fs.writeFileSync(bundlePath, bundle.replaceAll('../src/processor.js', './processor.js'));

// Copy index.html with the bundle and the build info.
const {version} = require(path.join(rootDir, 'package.json'));
const sha = execSync('git rev-parse --short HEAD', {cwd: rootDir}).toString().trim();
const buildInfo = `${version} • ${sha} • ${new Date().toISOString()}`;
const index = fs.readFileSync(path.join(__dirname, 'index.html'), 'utf8')
                  .replace('main.js', 'bundle.js')
                  .replace('</head>', `  <meta name="build" content="${buildInfo}">\n</head>`)
                  .replace(
                      /(<div class="about">[\s\S]*?)(\s*<\/div>)/,
                      `$1\n    <small class="build">${buildInfo}</small>$2`);
fs.writeFileSync(path.join(buildDir, 'index.html'), index);
