// Shows output as text in an element. A program can write without an end, so it is added a
// few times a second rather than at every write, and only the last part is kept.

const maximumSize = 200_000;
const interval = 50;

export class OutputLog
{
    constructor(element)
    {
        this.element = element;
        this.clear();
    }

    clear()
    {
        clearTimeout(this.timer);
        this.timer = null;
        this.pending = [];
        this.pendingSize = 0;
        this.shownSize = 0;
        this.element.replaceChildren();
    }

    // The kind is the class of the text: 'stdout', 'stderr' or 'note'.
    add(text, kind)
    {
        const last = this.pending.at(-1);

        if (last?.kind === kind)
            last.text += text;
        else
            this.pending.push({text, kind});

        this.pendingSize += text.length;

        if (this.pendingSize > 2 * maximumSize)
            this.dropPending();

        this.timer ??= setTimeout(() => this.show(), interval);
    }

    // A line of the page's own.
    addNote(text)
    {
        const last = this.pending.at(-1)?.text ?? this.element.textContent;
        this.add(`${last === '' || last.endsWith('\n') ? '' : '\n'}${text}\n`, 'note');
    }

    dropPending()
    {
        while (this.pendingSize - this.pending[0].text.length >= maximumSize)
            this.pendingSize -= this.pending.shift().text.length;

        const first = this.pending[0];
        first.text = first.text.slice(this.pendingSize - maximumSize);
        this.pendingSize = maximumSize;
    }

    show()
    {
        for (const {text, kind} of this.pending)
        {
            const part = document.createElement('span');
            part.className = kind;
            part.textContent = text;
            this.element.append(part);
        }

        this.shownSize += this.pendingSize;
        this.pending = [];
        this.pendingSize = 0;
        this.timer = null;

        while (this.shownSize > maximumSize && this.element.childNodes.length > 1)
        {
            this.shownSize -= this.element.firstChild.textContent.length;
            this.element.firstChild.remove();
        }

        this.element.scrollTop = this.element.scrollHeight;
    }
}
