// CI-only. Use a headed browser so Chromium reads the Windows clipboard,
// not its headless in-memory clipboard. No messages or images leave this page.
const { chromium } = require('playwright-core');
const { execFileSync } = require('node:child_process');
const assert = require('node:assert/strict');
(async () => {
  const browser = await chromium.launch({channel:'msedge',headless:false});
  try {
    const page = await browser.newPage();
    await page.setContent('<div role="textbox" contenteditable="true">Paste here</div>');
    const box = page.getByRole('textbox');
    await box.focus();
    await page.evaluate(() => {
      document.addEventListener('paste',async e => {
        e.preventDefault();
        const file = [...e.clipboardData.files].find(f=>f.type==='image/png');
        if(!file){window.out={types:[...e.clipboardData.types]};return;}
        const img = await createImageBitmap(file);
        const ctx = document.createElement('canvas').getContext('2d');
        ctx.drawImage(img,0,0);
        window.out=[img.width,img.height,...ctx.getImageData(0,0,1,1).data];
      });
    });
    execFileSync('./relay_test.exe',['--test-clipboard'],{stdio:'inherit'});
    await box.press('Control+v');
    await page.waitForFunction(()=>window.out,undefined,{timeout:10000});
    assert.deepEqual(await page.evaluate(()=>window.out),[137,77,240,20,10,255]);
    console.log('Windows Chromium Ctrl+V: image/png, 137x77, decoded pixel verified');
  } finally { await browser.close(); }
})().catch(err=>{console.error(err);process.exitCode=1;});
