#!/usr/bin/env python3
import requests
import os
import json
import sys

token = os.environ.get('ACMOJ_TOKEN')
git_url = 'https://github.com/ojbench/oj-eval-openhands-068-20260424144044.git'
problem_id = 2677

print(f"Submitting to problem {problem_id}...")
response = requests.post(
    f'https://acm.sjtu.edu.cn/OnlineJudge/api/v1/problem/{problem_id}/submit',
    params={'access_token': token},
    data={'language': 'git', 'code': git_url},
    timeout=30,
    proxies={'https': None, 'http': None}
)

print(f'Status Code: {response.status_code}')
if response.status_code == 200:
    try:
        result = response.json()
        print(json.dumps(result, indent=2))
        if 'id' in result:
            print(f"\n✅ Submission successful! ID: {result['id']}")
            with open('/workspace/submission_ids.log', 'a') as f:
                f.write(f"{result['id']}\n")
    except:
        print(f'Response text: {response.text}')
else:
    print(f'Error Response: {response.text}')
    sys.exit(1)
