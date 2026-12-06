// Native DOM plugin demo:  build_dom.bat  ->  oni examples/dom_demo.js
import dom from '../build/oni_dom.dll';
dom.install();                       // publishes document, Node, Element, DOMParser, ... on globalThis

document.title = 'DOM demo';
const list = document.createElement('ul');
list.id = 'list';
for (const name of ['alpha', 'beta', 'gamma']) {
  const li = document.createElement('li');
  li.textContent = name;
  li.classList.add('item');
  li.dataset.index = list.children.length;
  list.append(li);
}
document.body.append(list);

document.body.addEventListener('click', (e) => console.log('clicked', e.target.textContent));
document.querySelector('li:nth-child(2)').dispatchEvent(new MouseEvent('click', { bubbles: true }));

console.log(document.querySelectorAll('#list > li.item').length, 'items');
console.log(list.outerHTML);

const parsed = new DOMParser().parseFromString('<title>x</title><p class="a">hi <b>there</b></p>', 'text/html');
console.log(parsed.title, parsed.body.innerHTML);

// the window canvas is part of the tree and still draws normally
// const cv = document.querySelector('canvas');
// const ctx = cv.getContext('2d');
// ctx.fillStyle = '#264653'; ctx.fillRect(0, 0, cv.width, cv.height);
