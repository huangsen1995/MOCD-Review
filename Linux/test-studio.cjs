// End-to-end check of a relocated Linux release, including the native solver.
const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const { once } = require('node:events');
const { chromium } = require('playwright-core');

async function exercise() {
    const server = spawn('./mocd.sh', ['gui', '--no-browser'], {
        stdio: ['ignore', 'pipe', 'inherit']
    });
    let browser;
    try {
        const [line] = await once(server.stdout, 'data', {signal: AbortSignal.timeout(15000)});
        const url = line.toString().match(/http:\/\/127\.0\.0\.1:\d+\/[-_a-zA-Z0-9]+\//)[0];
        assert.equal((await fetch(new URL('/', url))).status, 404);
        assert.equal((await fetch(url + 'run/' + 'a'.repeat(32), {method:'POST'})).status, 403);
        browser = await chromium.launch({channel: 'chrome', headless: true});
        const page = await browser.newPage({viewport: {width:1440, height:900}});
        const errors = [];
        page.on('pageerror', err => errors.push(err.message));
        await page.goto(url);
        const waitFor = async (selector, text) => {
            await page.locator(selector).filter({hasText: text}).waitFor({timeout:15000});
        };
        await waitFor('#output', '4 组子集极小诊断');
        await waitFor('#score', '失败 2');
        assert.equal(await page.locator('#count').textContent(), '220');
        await page.locator('[data-d="2"]').click();
        assert.equal(await page.locator('[data-d="2"]').getAttribute('aria-pressed'), 'true');
        assert.match(await page.locator('[data-d="2"]').textContent(), /第 7 行/);
        for (const [key, title] of [['alg1','压缩结果'],['alg3','分割判定'],['alg2','诊断结果']]) {
            await page.locator('#' + key).click();
            await waitFor('#heading', title);
        }
        const editor = page.locator('#source');
        const code = (await editor.inputValue()).split('\n');
        assert.equal(code[6].trim(), 'max = b;');
        code[6] = '        max = c;';
        await editor.fill(code.join('\n'));
        await editor.press('Control+Enter');
        await waitFor('#output', '全部 4 组测试通过');
        await page.locator('#library').click();
        await page.locator('#search').fill('220');
        await page.locator('[data-id="220"]').click();
        await page.locator('#replace').click();
        await waitFor('#fileName', '220_');
        await page.locator('#mocd').click();
        await waitFor('#badge', '原式复核通过');
        assert.deepEqual(errors, []);
        console.log('PASS Linux Studio: 220 examples, algorithms 1/2/3, MOCD, D3, repair and reload');
    } finally {
        if (browser) await browser.close();
        server.kill('SIGINT');
    }
}
exercise().catch(error => { console.error(error); process.exitCode=1; });
