const path = require('path');
const { pathToFileURL } = require('url');

const {
  runDebugRouterProtocolSmoke,
} = require('./helpers/debug-router.js');

const PACKAGE_ROOT = path.resolve(__dirname, '..');
const CLI_PATH = path.join(PACKAGE_ROOT, 'dist', 'cli.js');
const TEMPLATE_PATH = path.join(
  __dirname,
  'fixtures',
  'hello_world.js'
);

runDebugRouterProtocolSmoke({
  packageRoot: PACKAGE_ROOT,
  cliPath: CLI_PATH,
  templateUrl: pathToFileURL(TEMPLATE_PATH).href,
})
  .then(() => {
    console.log('node-lynx DebugRouter protocol smoke finished successfully.');
    process.exit(0);
  })
  .catch((error) => {
    console.error(error instanceof Error ? error.stack || error.message : String(error));
    process.exit(1);
  });
