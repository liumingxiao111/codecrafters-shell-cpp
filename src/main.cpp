#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

std::vector<std::string> tokenize(const std::string& str, const char& delimiters) {
	std::vector<std::string> res;
    std::string cur;

    enum State {
        NORMAL,
        SINGLE,
        DOUBLE
    };

    State state = NORMAL;

    for (size_t i = 0; i < str.size(); ++i) {
        int c = str[i];

        if (state == NORMAL) {
            if (c == delimiters) {
                if (!cur.empty()) {
                    res.push_back(cur);
                    cur.clear();
                }
            }
            else if (c == '\'') {
                state = SINGLE;
            }
            else if (c == '"') {
                state = DOUBLE;
            }
            else if (c == '\\') {
				i++;
                cur += str[i];
            }
            else {
                cur += c;
            }
        }
        else if (state == SINGLE) {
            if (c == '\'') {
                state = NORMAL;
            }
            else {
                cur += c;
            }
        }
        else if (state == DOUBLE) {
            if (c == '"') {
                state = NORMAL;
            }
            else if (c == '\\') {
				i++;
                cur += str[i];
            }
            else {
                cur += c;
            }
        }
    }

    if (!cur.empty()) {
        res.push_back(cur);
    }

	// std::cout<<res.size()<<std::endl;
	// for (int i = 0; i < res.size(); i++) {
	// 	std::cout << res[i] << '|';
	// 	std::cout<<std::endl;
	// }

	return res;
}

int main() {
	// Flush after every std::cout / std:cerr
	std::cout << std::unitbuf;
	std::cerr << std::unitbuf;

	std::string input;

	while (1) {
		std::cout << "$ ";
		std::getline(std::cin, input);

		auto res = tokenize(input, ' ');

		if (res[0] == "echo") {

			std::string outpath;
			bool redirect = false;
			
			for (int i = 1; i < res.size(); i++) {
			    if (res[i] == ">" || res[i] == "1>") {
			        outpath = res[i + 1];
			        redirect = true;
			        break;
			    }
			}

			if(redirect){
				int saved = dup(STDOUT_FILENO);

				int fd = open(outpath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
				dup2(fd, STDOUT_FILENO);
				close(fd);

				for (int i = 1; i < res.size()-2; i++) {
					std::cout<<res[i]<<(i==res.size()-3?'\n':' ');
				}

				dup2(saved, STDOUT_FILENO);
				close(saved);
			}
			else{
				for (int i = 1; i < res.size(); i++) {
					std::cout<<res[i]<<(i==res.size()-1?'\n':' ');
				}
			}
		}
		else if (res[0] == "exit") {
			break;
		}
		else if (res[0] == "pwd") {
			std::filesystem::path currentDir = std::filesystem::current_path();
			std::cout << currentDir.string() << std::endl;
		}
		else if (res[0] == "cd") {
			if(res[1] == "~") {
				const char* path = std::getenv("HOME");
				std::filesystem::current_path(path);
			}
			else if (std::filesystem::exists(res[1])) {
				std::filesystem::current_path(res[1]);
			}
			else {
				std::cout<<"cd: "<<res[1]<<": No such file or directory"<<std::endl;
			}
		}
		else if (res[0] == "type") {
			if (res[1] == "echo" || res[1] == "cd" || res[1] == "exit" || res[1] == "type" || res[1] == "pwd") {
				std::cout << res[1] << " is a shell builtin" << std::endl;
			}
			else {
				const char* path = std::getenv("PATH");
				auto paths = tokenize(path, ':');
				bool is_find = false;

				for (const auto& p : paths) {
					std::filesystem::path full = std::filesystem::path(p) / res[1];

					if (access(full.c_str(), X_OK) == 0) {
						is_find = true;
						std::cout << res[1] << " is " << full.string() << std::endl;
						break;
					}
				}
				if (!is_find) {
					std::cout << res[1] << ": not found" << std::endl;
				}
			}
		}
		else {

			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ':');

			bool is_find = false;

			for (const auto& p : paths) {
			    std::filesystem::path full = std::filesystem::path(p) / res[0];
			
			    if (access(full.c_str(), X_OK) == 0) {
			        is_find = true;
				
			        std::vector<char*> cargs;
			        std::string outpath;
			        bool redirect = false;
				
			        for (int i = 0; i < res.size(); i++) {
			            if (res[i] == ">" || res[i] == "1>") {
			                outpath = res[i + 1];
			                redirect = true;
			                break;
			            }
			            cargs.push_back((char*)res[i].c_str());
			        }
				
			        cargs.push_back(nullptr);
				
			        pid_t pid = fork();
				
			        if (pid == 0) {
			            if (redirect) {
			                int fd = open(outpath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			                dup2(fd, STDOUT_FILENO);
			                close(fd);
			            }
					
			            execv(full.c_str(), cargs.data());
					
			            perror("execv failed");
			            exit(1);
			        }
			        else {
			            waitpid(pid, nullptr, 0);
			        }
				
			        break;
			    }
			}

			if(!is_find){
				std::cout<<res[0]<<": command not found"<<std::endl;
			}
		}
	}

	return 0;
}
