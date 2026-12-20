"""W11 reference: synthetic vibration, trial-wise split, full INT8 export.

These data demonstrate the workflow. They are not recordings of a real machine.
Run: python train_export.py --out artifacts
"""
from pathlib import Path
import argparse, hashlib, json, os, platform
os.environ.setdefault('TF_CPP_MIN_LOG_LEVEL','2')
os.environ.setdefault('TF_NUM_INTRAOP_THREADS','2')
os.environ.setdefault('TF_NUM_INTEROP_THREADS','2')
import numpy as np
import tensorflow as tf

SEED=439
N=128
FS=200
FEATURES=['mean','std_population','rms','abs_peak']

def features(x):
    x=np.asarray(x,dtype=np.float32)
    return np.array([x.mean(),x.std(),np.sqrt(np.mean(x*x)),np.max(np.abs(x))],np.float32)

def dataset():
    rows=[];raw=[];labels=[];splits=[];trials=[]
    # Each independent trial is assigned before its windows are extracted.
    for label in range(2):
        for trial in range(30):
            rng=np.random.default_rng(SEED+label*1000+trial)
            split='train' if trial<20 else 'val' if trial<25 else 'test'
            t=np.arange(N*8,dtype=np.float64)/FS
            phase=rng.uniform(0,2*np.pi);freq=rng.uniform(14.5,15.5)
            x=rng.uniform(.7,.9)*np.sin(2*np.pi*freq*t+phase)
            x+=rng.normal(0,.04,len(t))+rng.uniform(-.08,.08)
            if label:
                x+=rng.uniform(.65,.85)*np.sin(2*np.pi*55*t+phase*.3)
            for window in range(8):
                chunk=x[window*N:(window+1)*N].astype(np.float32)
                rows.append(features(chunk));raw.append(chunk);labels.append(label)
                splits.append(split);trials.append(f'c{label}_trial{trial:02d}')
    return np.array(rows),np.array(raw),np.array(labels,np.int64),np.array(splits),np.array(trials)

def quantize(x,scale,zero):
    # Round half away from zero on the scaled value, then add the zero point.
    a=np.asarray(x,dtype=np.float32)/np.float32(scale)
    rounded=np.copysign(np.floor(np.abs(a)+.5),a)
    return np.clip(rounded+zero,-128,127).astype(np.int8)

def cm(y,p):
    return np.bincount(y*2+p,minlength=4).reshape(2,2).tolist()

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--out',type=Path,default=Path('artifacts'));args=ap.parse_args()
    out=args.out;out.mkdir(parents=True,exist_ok=True)
    tf.keras.utils.set_random_seed(SEED)
    tf.config.experimental.enable_op_determinism()
    x,raw,y,split,trial=dataset()
    masks={k:split==k for k in ('train','val','test')}
    ids={k:set(trial[v]) for k,v in masks.items()}
    assert not(ids['train']&ids['val'] or ids['train']&ids['test'] or ids['val']&ids['test'])
    mean=x[masks['train']].mean(0);std=x[masks['train']].std(0)
    std=np.where(std<1e-6,1.,std).astype(np.float32)
    normalized=((x-mean)/std).astype(np.float32)
    model=tf.keras.Sequential([tf.keras.layers.Input(shape=(4,)),tf.keras.layers.Dense(8,activation='relu'),tf.keras.layers.Dense(2,activation='softmax')])
    model.compile(optimizer=tf.keras.optimizers.Adam(.01),loss='sparse_categorical_crossentropy',metrics=['accuracy'])
    # Fixed epochs: test set is never used for checkpoint or threshold selection.
    history=model.fit(normalized[masks['train']],y[masks['train']],epochs=35,batch_size=32,
                      validation_data=(normalized[masks['val']],y[masks['val']]),verbose=0)
    model.save(out/'vibration.keras')
    float_converter=tf.lite.TFLiteConverter.from_keras_model(model)
    float_bytes=float_converter.convert();(out/'vibration_float.tflite').write_bytes(float_bytes)
    converter=tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations=[tf.lite.Optimize.DEFAULT]
    # Alternating classes occur in the selected train rows; no val/test calibration.
    cal=normalized[masks['train']][::2]
    converter.representative_dataset=lambda:([v.reshape(1,4)] for v in cal)
    converter.target_spec.supported_ops=[tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type=tf.int8;converter.inference_output_type=tf.int8
    model_bytes=converter.convert();(out/'vibration_int8.tflite').write_bytes(model_bytes)
    interpreter=tf.lite.Interpreter(model_content=model_bytes,num_threads=1)
    interpreter.allocate_tensors()
    inp=interpreter.get_input_details()[0];output=interpreter.get_output_details()[0]
    assert inp['dtype']==np.int8 and output['dtype']==np.int8
    assert inp['shape'].tolist()==[1,4] and output['shape'].tolist()==[1,2]
    scale,zero=inp['quantization'];oscale,ozero=output['quantization']
    assert scale>0 and oscale>0
    test_x=normalized[masks['test']];test_y=y[masks['test']]
    q=quantize(test_x,scale,zero);pred=[];outputs=[]
    for row in q:
        interpreter.set_tensor(inp['index'],row.reshape(1,4));interpreter.invoke()
        result=interpreter.get_tensor(output['index'])[0];outputs.append(result);pred.append(int(result.argmax()))
    float_pred=np.asarray(model(test_x,training=False)).argmax(1)
    pred=np.array(pred);outputs=np.array(outputs)
    tensors=interpreter.get_tensor_details()
    assert not any(t['dtype']==np.float32 for t in tensors), 'float tensor remains in INT8 graph'
    from tensorflow.lite.python import schema_py_generated as schema
    flat_model=schema.Model.GetRootAsModel(model_bytes,0)
    enum_names={v:k for k,v in vars(schema.BuiltinOperator).items() if isinstance(v,int)}
    ops=[]
    for i in range(flat_model.OperatorCodesLength()):
        op=flat_model.OperatorCodes(i);ops.append({'name':enum_names[op.BuiltinCode()],'version':op.Version()})
    assert {o['name'] for o in ops}<={'FULLY_CONNECTED','SOFTMAX'}
    manifest={'data_origin':'synthetic; no physical sensor recordings','seed':SEED,'board_target':'NUCLEO-F439ZI',
      'sample_rate_hz':FS,'window_samples':N,'training_window_hop':N,'features':FEATURES,'input_shape':[1,4],
      'output_shape':[1,2],'classes':['normal_synthetic','anomaly_synthetic'],'parameters':model.count_params(),
      'split_windows':{k:int(v.sum()) for k,v in masks.items()},'split_trials':{k:len(v) for k,v in ids.items()},
      'normalization_fit':'train trials only','mean':mean.tolist(),'std':std.tolist(),
      'input_scale':scale,'input_zero_point':zero,'output_scale':oscale,'output_zero_point':ozero,
      'rounding':'round half away from zero on x/scale, then add zero_point and saturate',
      'operators':ops,'float_tflite_bytes':len(float_bytes),'int8_tflite_bytes':len(model_bytes),
      'float_test_accuracy':float(np.mean(float_pred==test_y)),'int8_test_accuracy':float(np.mean(pred==test_y)),
      'float_confusion_matrix':cm(test_y,float_pred),'int8_confusion_matrix':cm(test_y,pred),
      'float_int8_class_disagreements':int(np.sum(pred!=float_pred)),
      'model_sha256':hashlib.sha256(model_bytes).hexdigest(),'python':platform.python_version(),
      'tensorflow':tf.__version__,'numpy':np.__version__,'physical_board_tested':False}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
    np.savez(out/'dataset.npz',features=x,windows=raw,labels=y,split=split,trial=trial)
    chosen=np.r_[np.where(test_y==0)[0][:4],np.where(test_y==1)[0][:4]]
    golden=[{'index':int(i),'label':int(test_y[i]),'raw':raw[masks['test']][i].tolist(),
             'features':x[masks['test']][i].tolist(),'normalized':test_x[i].tolist(),
             'input_int8':q[i].tolist(),'output_int8':outputs[i].tolist(),'predicted':int(pred[i])} for i in chosen]
    (out/'golden.json').write_text(json.dumps(golden,indent=2)+'\n')
    header='#pragma once\n#include <stdint.h>\nextern const unsigned char g_model[];\nextern const unsigned int g_model_len;\n'
    (out/'model_data.h').write_text(header)
    body=',\n'.join('  '+', '.join(f'0x{b:02x}' for b in model_bytes[i:i+16]) for i in range(0,len(model_bytes),16))
    (out/'model_data.cc').write_text('#include "model_data.h"\nalignas(16) const unsigned char g_model[] = {\n'+body+'\n};\nconst unsigned int g_model_len = sizeof(g_model);\n')
    floats=lambda a:', '.join(format(float(v),'.9e')+'f' for v in a)
    prep='#pragma once\n#include <stdint.h>\n'
    prep+=f'static const float kFeatureMean[4] = {{{floats(mean)}}};\nstatic const float kFeatureStd[4] = {{{floats(std)}}};\n'
    prep+=f'static const float kInputScale = {scale:.9e}f;\nstatic const int kInputZero = {zero};\n'
    prep+='static const int8_t kGoldenInput[8][4] = {\n'+',\n'.join(' {'+', '.join(map(str,g['input_int8']))+'}' for g in golden)+'\n};\n'
    prep+='static const int8_t kGoldenOutput[8][2] = {\n'+',\n'.join(' {'+', '.join(map(str,g['output_int8']))+'}' for g in golden)+'\n};\n'
    prep+='static const float kGoldenRaw[8][128] = {\n'+',\n'.join(' {'+floats(g['raw'])+'}' for g in golden)+'\n};\n'
    (out/'preprocessing.h').write_text(prep)
    print(json.dumps(manifest,indent=2,ensure_ascii=False))

if __name__=='__main__':main()
