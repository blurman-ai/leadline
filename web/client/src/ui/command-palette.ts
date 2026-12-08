export interface CommandItem {
  id: string;
  title: string;
  hint: string;
  action(): void;
}

function fuzzyMatch(text: string, query: string): boolean {
  const haystack = text.toLowerCase();
  const needle = query.toLowerCase().trim();
  if (!needle) return true;
  let at = 0;
  for (const char of needle) {
    at = haystack.indexOf(char, at);
    if (at < 0) return false;
    at += 1;
  }
  return true;
}

export class CommandPalette {
  private readonly root: HTMLDivElement;
  private readonly input: HTMLInputElement;
  private readonly list: HTMLDivElement;
  private commands: CommandItem[] = [];
  private selected = 0;

  constructor(parent: HTMLElement) {
    this.root = document.createElement('div');
    this.root.className = 'palette-backdrop hidden';
    const panel = document.createElement('div');
    panel.className = 'command-palette';
    this.input = document.createElement('input');
    this.input.placeholder = 'Type a command…';
    this.input.setAttribute('aria-label', 'Command palette');
    this.list = document.createElement('div');
    this.list.className = 'command-list';
    panel.append(this.input, this.list);
    this.root.appendChild(panel);
    parent.appendChild(this.root);
    this.root.addEventListener('click', (event) => {
      if (event.target === this.root) this.close();
    });
    this.input.addEventListener('input', () => {
      this.selected = 0;
      this.render();
    });
    this.input.addEventListener('keydown', (event) => this.onKey(event));
  }

  open(commands: CommandItem[]): void {
    this.commands = commands;
    this.selected = 0;
    this.root.classList.remove('hidden');
    this.input.value = '';
    this.render();
    this.input.focus();
  }

  close(): void {
    this.root.classList.add('hidden');
  }

  get isOpen(): boolean {
    return !this.root.classList.contains('hidden');
  }

  private onKey(event: KeyboardEvent): void {
    const rows = this.filtered();
    if (event.key === 'Escape') this.close();
    else if (event.key === 'ArrowDown') {
      this.selected = Math.min(rows.length - 1, this.selected + 1);
      this.render();
      event.preventDefault();
    } else if (event.key === 'ArrowUp') {
      this.selected = Math.max(0, this.selected - 1);
      this.render();
      event.preventDefault();
    } else if (event.key === 'Enter') {
      rows[this.selected]?.action();
      this.close();
      event.preventDefault();
    }
  }

  private filtered(): CommandItem[] {
    return this.commands.filter((command) => fuzzyMatch(`${command.title} ${command.hint}`, this.input.value));
  }

  private render(): void {
    this.list.innerHTML = '';
    const rows = this.filtered();
    if (!rows.length) {
      const empty = document.createElement('div');
      empty.className = 'empty-state';
      empty.textContent = 'No command matches.';
      this.list.appendChild(empty);
      return;
    }
    rows.forEach((command, index) => {
      const row = document.createElement('button');
      row.type = 'button';
      row.className = index === this.selected ? 'command-row active' : 'command-row';
      const title = document.createElement('span');
      title.textContent = command.title;
      const hint = document.createElement('kbd');
      hint.textContent = command.hint;
      row.append(title, hint);
      row.addEventListener('click', () => {
        command.action();
        this.close();
      });
      this.list.appendChild(row);
    });
  }
}
