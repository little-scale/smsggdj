// The renderer owns synthesis and the mixer. This end of the direct
// worker channel just feeds stereo samples to the device, even while the
// page is busy. A credit is returned only after the last frame of a block.
class PlayerOutput extends AudioWorkletProcessor {
  constructor() {
    super();
    this.blocks = new Array(3);
    this.head = this.count = this.offset = 0;
    this.ready = this.stopped = false;
    this.port.onmessage = ({ data }) => {
      if (data === null) {
        this.stopped = true;
        this.link?.close();
        this.port.close();
        return;
      }
      if (data.link) {
        this.link = data.link;
        this.link.onmessage = ({data}) => this.enqueue(data);
        for (let i = 0; i < this.blocks.length; i++) this.link.postMessage(1);
      }
    };
  }

  enqueue(data) {
      this.blocks[(this.head + this.count) % this.blocks.length] = data;
      if (++this.count === this.blocks.length || data.status.ended) this.ready = true;

  }

  process(inputs, outputs) {
    if (this.stopped) return false;
    if (!this.ready) return true; // Web Audio supplies zeroed output.
    const left = outputs[0][0], right = outputs[0][1];
    let n = 0;
    while (n < left.length) {
      if (!this.count) {
        // A starved renderer must refill, not skip song samples to catch up.
        this.ready = false;
        break;
      }
      const item = this.blocks[this.head], block = item.pcm;
      while (n < left.length && this.offset < block.length) {
        left[n] = block[this.offset++];
        right[n++] = block[this.offset++];
      }
      if (this.offset === block.length) {
        this.blocks[this.head] = null;
        this.head = (this.head + 1) % this.blocks.length;
        this.count--;
        this.offset = 0;
        this.link.postMessage(1);
        this.port.postMessage(item.status);
      }
    }
    return true;
  }
}

registerProcessor("smdj-output", PlayerOutput);
