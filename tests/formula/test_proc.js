// test wrapper around the page's own Lab processor: events [frame, message] applied at block starts, exactly as port messages would land
class LabTest extends Lab {
  constructor(o) { super(); this.ev = (o.processorOptions && o.processorOptions.events) || []; this.fr = 0; }
  process(i, o) {
    while (this.ev.length && this.ev[0][0] <= this.fr) this.port.onmessage({ data: this.ev.shift()[1] });
    this.fr += o[0][0].length; return super.process(i, o);
  }
}
registerProcessor('formula-test', LabTest);
