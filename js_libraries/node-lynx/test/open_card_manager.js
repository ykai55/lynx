const path = require('path');
const { pathToFileURL } = require('url');

const {
  HeadlessOpenCardManager,
  LynxEnv,
  WindowedOpenCardManager,
} = require('../dist/index.js');
const {
  runOpenCardManagerTests,
} = require('./helpers/open-card-cases.js');

const TEMPLATE_PATH = path.join(
  __dirname,
  'fixtures',
  'hello_world.js'
);

async function main() {
  await runOpenCardManagerTests({
    HeadlessOpenCardManager,
    LynxEnv,
    WindowedOpenCardManager,
    fixtureUrl: pathToFileURL(TEMPLATE_PATH).href,
  });
}

main()
  .then(() => {
    console.log('open card manager tests finished successfully.');
    process.exit(0);
  })
  .catch((error) => {
    console.error('open card manager tests failed:', error);
    process.exit(1);
  });
