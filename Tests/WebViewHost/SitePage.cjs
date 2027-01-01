// A page of the site in Chrome, for tests that add frames to it.

const {Browser, waitFor} = require('../WebCompiler/Browser.cjs');
const {startStaticServer} = require('../WebWindow/StaticServer.cjs');

// WebGPU without a graphics card, as in WindowTests.cjs.
const webGpuOptions = [
    '--enable-unsafe-webgpu',
    ...(process.platform === 'linux'
            ? ['--enable-features=Vulkan', '--use-vulkan=swiftshader',
               '--use-webgpu-adapter=swiftshader', '--use-angle=swiftshader']
            : []),
];

class SitePage
{
    static async open(chrome, site)
    {
        const page = new SitePage();

        try
        {
            page.server = await startStaticServer(site);
            page.browser = await Browser.start(
                chrome, [...webGpuOptions, '--window-size=800,600']);
            await page.load();
        }
        catch (error)
        {
            await page.close();
            throw error;
        }

        return page;
    }

    // Any page of the origin, in the folder that has the site's files.
    async load()
    {
        const index = await (await fetch(this.server.address)).text();
        const [, folder] = index.match(/<base href="([^"]+)">/);
        const url = `${this.server.address}${folder}Licenses.html`;

        await this.browser.send('Page.navigate', {url});
        await waitFor(() => this.evaluate(
            'location.pathname.endsWith("Licenses.html") && document.readyState === "complete"'),
                      'the page');
    }

    evaluate(expression) { return this.browser.evaluate(expression); }

    // The screenshot of a part of the page, how many colours it has and the one in its
    // middle, as [red, green, blue].
    async capture(part = {x: 0, y: 0, width: 400, height: 300})
    {
        const {data} = await this.browser.send('Page.captureScreenshot', {
            format: 'png', clip: {...part, scale: 1}});
        const pixels = await this.evaluate(`(async () =>
        {
            const image = new Image();
            image.src = 'data:image/png;base64,${data}';
            await image.decode();

            const canvas = new OffscreenCanvas(image.width, image.height);
            const context = canvas.getContext('2d');
            context.drawImage(image, 0, 0);

            const {data} = context.getImageData(0, 0, image.width, image.height);
            const middle = context.getImageData(image.width / 2, image.height / 2, 1, 1).data;

            return {
                colours: new Set(new Uint32Array(data.buffer)).size,
                middle: [...middle].slice(0, 3),
            };
        })()`);

        return {data, ...pixels};
    }

    async close()
    {
        await this.browser?.close();
        this.server?.stop();
    }
}

module.exports = {SitePage, waitFor};
