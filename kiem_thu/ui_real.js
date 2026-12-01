// Kiểm thử giao diện web THẬT của firmware (PAGE_HTML) qua cầu nối tới smartlock.ino
const { chromium } = require('playwright');
const B = 'http://127.0.0.1:8930';
const res = []; const check = (n, c, i = '') => res.push([n, !!c, i]);
(async () => {
  const b = await chromium.launch({ executablePath: process.env.CHROME || undefined, args: ['--no-sandbox'] });
  for (const path of ['/', '/screen']) for (const w of [320, 375, 768, 1280]) {
    const p = await b.newPage({ viewport: { width: w, height: 800 } }); await p.goto(B + path); await p.waitForTimeout(1200);
    const r = await p.evaluate(() => [document.documentElement.scrollWidth, document.documentElement.clientWidth]);
    check(`Không tràn ngang ${path} @${w}px`, r[0] <= r[1], r); await p.close();
  }
  const p = await b.newPage({ viewport: { width: 375, height: 900 } });
  const t = async (s) => (await p.textContent(s)).trim();
  const key = async (code) => { for (const c of code) await p.click(`.pad button:text-is("${c}")`); await p.click('.pad .ok'); await p.waitForTimeout(400); };
  await p.goto(B + '/'); await p.waitForTimeout(1300);
  check('Mở trang: LOCKED', (await t('#big')) === 'LOCKED', await t('#big'));
  check('Cảnh báo PIN mặc định hiện', await p.isVisible('#warn'));
  check('Ô Camera AI hiện "mất kết nối" khi chưa có máy chủ AI', (await t('#sAi')).includes('mất kết nối'), await t('#sAi'));
  check('Chấm "Trực tuyến"', (await t('#liveTxt')) === 'Trực tuyến');
  const fs = await p.evaluate(() => getComputedStyle(document.getElementById('oldPin')).fontSize);
  check('Ô nhập chữ 16px (iPhone không tự phóng to)', fs === '16px', fs);
  const hs = await p.evaluate(() => [...document.querySelectorAll('.pad button, .btn, summary')].map(e => e.getBoundingClientRect().height));
  check('Nút bấm cao ≥ 44px', Math.min(...hs.filter(h => h > 0)) >= 44, Math.min(...hs.filter(h => h > 0)));
  await p.click('.pad button:text-is("1")'); await p.click('.pad button:text-is("2")');
  check('Ô chấm hiện ●● khi bấm 2 số', (await t('#dots')) === '●●', await t('#dots'));
  await p.click('.pad .clr');
  await key('1234');
  check('Nhập 1234: báo "Mở khóa thành công!"', (await t('#msg')) === 'Mở khóa thành công!', await t('#msg'));
  await p.waitForTimeout(900);
  check('Màn hình OPEN + "Mời vào!"', (await t('#big')) === 'OPEN' && (await t('#smsg')).includes('Mời vào'), [await t('#big'), await t('#smsg')]);
  await p.waitForTimeout(5200);
  check('Sau ~5s tự khóa: LOCKED', (await t('#big')) === 'LOCKED', await t('#big'));
  await key('0000');
  check('Sai lần 1: "Sai PIN! Còn 2 lần thử"', (await t('#msg')) === 'Sai PIN! Còn 2 lần thử', await t('#msg'));
  await p.waitForTimeout(1100);
  check('Dòng "Còn 2 lần thử" dưới bàn phím', (await t('#tries')) === 'Còn 2 lần thử', await t('#tries'));
  await key('0001'); await key('0002');
  check('Sai lần 3: báo tạm khóa 30s', (await t('#msg')).includes('Tạm khóa 30s'), await t('#msg'));
  await p.waitForTimeout(1100);
  check('Màn hình "! ALARM !" nhấp nháy', (await t('#big')) === '! ALARM !' && (await p.getAttribute('#big', 'class')).includes('blink'), await t('#big'));
  check('Ô báo động "BÁO ĐỘNG"', (await t('#sAlarm')).includes('BÁO ĐỘNG'));
  await key('1234');
  check('Đang tạm khóa nhập đúng vẫn bị từ chối', (await t('#msg')).includes('Thử lại sau'), await t('#msg'));
  await p.goto(B + '/__tick?ms=15500'); await p.goto(B + '/'); await p.waitForTimeout(1300);
  check('Hết báo động còn tạm khóa: "WAIT ..s"', /^WAIT \d+s$/.test(await t('#big')), await t('#big'));
  await p.goto(B + '/__tick?ms=16000'); await p.goto(B + '/'); await p.waitForTimeout(1300);
  check('Hết tạm khóa: LOCKED', (await t('#big')) === 'LOCKED', await t('#big'));
  await p.click('summary:text("Đổi mã PIN")');
  await p.fill('#oldPin', '1234'); await p.fill('#newPin', '1111'); await p.click('text=Lưu'); await p.waitForTimeout(400);
  check('Đổi sang 1111: bị chặn "quá dễ đoán"', (await t('#msg')).includes('dễ đoán'), await t('#msg'));
  await p.fill('#oldPin', '1234'); await p.fill('#newPin', '12'); await p.click('text=Lưu'); await p.waitForTimeout(300);
  check('PIN mới 2 số: chặn ngay ở trình duyệt', (await t('#msg')).includes('4-8'), await t('#msg'));
  await p.fill('#oldPin', '1234'); await p.fill('#newPin', '2580'); await p.click('text=Lưu'); await p.waitForTimeout(1300);
  check('Đổi sang 2580 thành công', (await t('#msg')) === 'Đổi PIN thành công!', await t('#msg'));
  check('Ô PIN được xóa sau khi gửi', (await p.inputValue('#oldPin')) === '' && (await p.inputValue('#newPin')) === '');
  check('Hết cảnh báo PIN mặc định', !(await p.isVisible('#warn')));
  const logs = await p.$$eval('#log li', (l) => l.map((x) => x.textContent));
  check('Nhật ký hiện các sự kiện', logs.length >= 5 && logs[0].includes('Đã đổi PIN'), logs.slice(0, 3));
  await p.goto(B + '/face/ping'); await p.goto(B + '/'); await p.waitForTimeout(1300);
  check('Có ping máy chủ AI: "Camera AI: trực tuyến"', (await t('#sAi')).includes('trực tuyến'), await t('#sAi'));
  await p.click('text=Khóa ngay'); await p.waitForTimeout(300);
  check('Nút "Khóa ngay": "Đã khóa cửa"', (await t('#msg')) === 'Đã khóa cửa', await t('#msg'));
  await fetch(B + '/__down?on=1'); await p.waitForTimeout(1500);
  check('Mất kết nối: "MẤT KẾT NỐI" + chấm đỏ', (await t('#big')) === 'MẤT KẾT NỐI' && (await t('#liveTxt')) === 'Mất kết nối', [await t('#big'), await t('#liveTxt')]);
  await key('2580');
  check('Mất kết nối khi bấm OK: báo lỗi, không treo', (await t('#msg')).includes('Mất kết nối'), await t('#msg'));
  await fetch(B + '/__down?on=0'); await p.waitForTimeout(1500);
  check('Có lại kết nối: tự hiện lại trạng thái', ['LOCKED', 'OPEN'].includes(await t('#big')), await t('#big'));
  
  const s = await b.newPage({ viewport: { width: 800, height: 420 } }); await s.goto(B + '/screen'); await s.waitForTimeout(1300);
  check('/screen: ẩn bàn phím và tiêu đề', !(await s.isVisible('.pad')) && !(await s.isVisible('header')) && (await s.isVisible('#big')));
  
  await b.close();
  let ok = 0; for (const [n, g, i] of res) { if (g) ok++; console.log((g ? 'ĐẠT ' : 'SAI ') + n + (g ? '' : '  <-- ' + JSON.stringify(i))); }
  console.log(`\nTổng: ${ok}/${res.length} đạt`);
})();
