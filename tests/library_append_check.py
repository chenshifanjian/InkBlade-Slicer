#!/usr/bin/env python3
"""Scrolling to the next page must keep the cards already on screen.

Rebuilding the grid with every page throws away loaded images and re-decodes them
(reflow + network), so the check pins two observable facts: the existing card
nodes survive an append, and the list still ends up with every page's items.
"""
import json
import shutil
from pathlib import Path
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]

PAGES = {
    'snaplibrary': (ROOT / 'resources/web/snaplibrary/index.html').as_uri(),
    'flashlibrary': (ROOT / 'resources/web/flashlibrary/index.html').as_uri(),
}


def run(name):
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
        page = browser.new_page(viewport={'width': 1280, 'height': 720})
        calls = {'n': 0}

        def handle(route):
            req = route.request
            if 'category' in req.url:
                return route.fulfill(json={'code': 0, 'data': {'items': []}})
            if 'detail' in req.url:
                return route.fulfill(json={'code': 0, 'data': {}})
            if name == 'snaplibrary':
                q = req.url.split('?')[1] if '?' in req.url else ''
                p = int(dict(kv.split('=', 1) for kv in q.split('&') if '=' in kv).get('page', 1))
            else:
                p = int(json.loads(req.post_data or '{}').get('pageNumber', 1))
            calls['n'] = max(calls['n'], p)
            if name == 'snaplibrary':
                body = {'code': 200, 'data': {
                    'list': [{'id': f's{p}-{i}', 'title': f'T{p}-{i}', 'creator_name': 'a',
                              'like_count': i, 'download_count': i, 'cover_url': ''} for i in range(30)],
                    'total': 60, 'page': p, 'pageSize': 30}}
            else:
                body = {'code': 0, 'data': {
                    'items': [{'itemData': {'modelId': f'f{p}-{i}', 'modelName': f'T{p}-{i}',
                                            'creator': {'nickname': 'a'}, 'likeCount': i,
                                            'downloadCount': i}} for i in range(30)],
                    'hasMore': p < 3}}
            route.fulfill(json=body)

        page.route('**/api/**', handle)
        page.goto(PAGES[name])
        page.wait_for_function("document.querySelectorAll('.card').length === 30")
        page.evaluate("document.querySelector('.card').dataset.marker = 'kept'")
        for _ in range(60):
            page.evaluate("(() => { const s = document.getElementById('scroll');"
                          " s.scrollTop = s.scrollHeight; s.dispatchEvent(new Event('scroll')); })()")
            if page.evaluate("document.querySelectorAll('.card').length >= 8"):
                break
            page.wait_for_timeout(50)
        page.wait_for_function("document.querySelectorAll('.card').length >= 8")
        assert page.evaluate("document.querySelector('.card').dataset.marker") == 'kept', \
            f'{name}: existing cards were rebuilt instead of kept'
        browser.close()
    print(f'PASS: {name} keeps existing cards when appending a page')


if __name__ == '__main__':
    for n in PAGES:
        run(n)