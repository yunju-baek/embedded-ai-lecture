"""Standard-library checks; no training framework required."""
from pathlib import Path
import hashlib, json, math

def quant(x,s,z):
    v=x/s
    r=math.floor(v+.5) if v>=0 else math.ceil(v-.5)
    return max(-128,min(127,r+z))

def main():
    base=Path(__file__).resolve().parents[1]/'artifacts'
    m=json.loads((base/'manifest.json').read_text())
    assert hashlib.sha256((base/'vibration_int8.tflite').read_bytes()).hexdigest()==m['model_sha256']
    assert m['input_shape']==[1,4] and m['output_shape']==[1,2]
    assert m['parameters']==58 and m['split_windows']=={'train':320,'val':80,'test':80}
    golden=json.loads((base/'golden.json').read_text())
    for g in golden:
        x=g['raw'];n=len(x);mean=sum(x)/n
        feat=[mean,math.sqrt(sum((v-mean)**2 for v in x)/n),math.sqrt(sum(v*v for v in x)/n),max(map(abs,x))]
        assert max(abs(a-b) for a,b in zip(feat,g['features']))<1e-5
        norm=[(v-a)/b for v,a,b in zip(feat,m['mean'],m['std'])]
        q=[quant(v,m['input_scale'],m['input_zero_point']) for v in norm]
        assert q==g['input_int8']
    assert [quant(v,.1,-3) for v in (0,.26,-.26,20,-20)]==[-3,0,-6,127,-128]
    assert quant(.125,.25,-4)==-3 and quant(-.125,.25,-4)==-5
    print('PASS: model hash, 8 golden feature/INT8 inputs, quantization examples')
    print('This checks package consistency. It does not execute the MCU or TFLM.')

if __name__=='__main__':main()
